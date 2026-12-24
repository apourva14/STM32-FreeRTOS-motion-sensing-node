#!/bin/sh
# run.sh - One command for everything. Run it from the project folder.
#
#   ./run.sh setup    make the Docker image with all the tools (once, ~5-10 min)
#   ./run.sh build    compile the firmware -> build/app.elf and build/app.bin
#   ./run.sh test     build, then run the automated simulation tests
#   ./run.sh demo     build, then show a guided simulation (no typing needed)
#   ./run.sh sim      build, then open the simulator so you can try it yourself
#   ./run.sh plot     live roll/pitch/yaw plot of a running "sim" (2nd window)
#   ./run.sh sdlogs   copy the log files off the simulated SD card, as CSV too
#   ./run.sh flash    put build/app.bin on a real Nucleo board (needs st-flash)
#   ./run.sh clean    delete the build folder
#
# Everything except "flash" runs inside Docker, so the only thing you have
# to install is Docker Desktop. The Docker image ("motion-node") holds the
# ARM compiler, CMake and the Renode simulator; docker/Dockerfile lists it all.
#
# Each command below is a few lines of plain shell. Read them: they show the
# real commands, so you can also type them yourself without this script.

set -eu

IMAGE=motion-node

# Run a command inside the Docker image, with this folder mounted as /work.
# "-it" (interactive) is only added for "sim", where you type commands.
in_docker() {
    docker run --rm $DOCKER_FLAGS -v "$PWD":/work -w /work "$IMAGE" sh -c "$1"
}
DOCKER_FLAGS=""

check_docker() {
    if ! command -v docker >/dev/null 2>&1; then
        echo "Docker is not installed. Get Docker Desktop: https://www.docker.com/products/docker-desktop/"
        exit 1
    fi
    if ! docker info >/dev/null 2>&1; then
        echo "Docker is installed but not running. Start Docker Desktop, wait for it, then try again."
        exit 1
    fi
    if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
        echo "The Docker image '$IMAGE' does not exist yet: making it now (only needed once)."
        setup
    elif ! docker run --rm "$IMAGE" sh -c "command -v mkfs.vfat" >/dev/null 2>&1; then
        # Phase 2 added the SD card tools (dosfstools, mtools) to docker/Dockerfile.
        echo "The Docker image '$IMAGE' is from before Phase 2 (no SD card tools): updating it."
        setup
    fi
}

setup() {
    docker build -t "$IMAGE" docker/
    echo
    echo "Done. Next: ./run.sh build"
}

build() {
    check_docker
    # The build folder remembers where it was created. If it was made
    # outside Docker (different paths), start it again from scratch.
    in_docker '
        if [ -f build/CMakeCache.txt ] && ! grep -q "CMAKE_HOME_DIRECTORY:INTERNAL=/work$" build/CMakeCache.txt; then
            echo "build/ was made outside Docker: recreating it."
            rm -rf build
        fi
        if [ ! -f build/CMakeCache.txt ]; then
            cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-gcc.cmake > /dev/null
        fi
        cmake --build build
        # The simulated microSD card: an empty 1 GiB FAT32 disk image. Only
        # made if missing, so the log files of earlier runs stay on it.
        if [ ! -f build/sd.img ]; then
            truncate -s 1G build/sd.img && mkfs.vfat -F 32 -n MOTIONNODE build/sd.img > /dev/null
            echo "Made an empty simulated SD card: build/sd.img"
        fi
    '
    echo
    echo "Built build/app.elf (for the simulator and debugger) and build/app.bin (for flashing)."
}

run_tests() {
    build
    echo
    echo "Running the simulation tests (renode/phase1.robot, renode/phase2.robot), about two minutes..."
    # The full output is long; show one line per test. The detailed report
    # (open it in a web browser) goes to build/test-results/log.html.
    in_docker '
        renode-test renode/phase1.robot renode/phase2.robot -r build/test-results > build/test-results.txt 2>&1
        status=$?
        grep -E "Finished test|Tests finished" build/test-results.txt \
            | sed -e "s/.*Finished test .\(phase[0-9]\)\./\1: /" -e "s/. in [0-9.]* seconds with status/  ->/" \
            | sed -e "s/\x1b\[[0-9;]*m//g"
        exit $status
    ' && result=0 || result=$?
    echo
    if [ "$result" -eq 0 ]; then
        echo "All tests passed."
    else
        echo "Some tests FAILED. Details: build/test-results.txt and build/test-results/log.html"
    fi
    return "$result"
}

demo() {
    build
    echo
    echo "Starting the guided demo (renode/demo.py)..."
    echo "Lines starting with '>>' explain what is happening. The others are what"
    echo "the board reported, decoded from its binary telemetry, with the board's"
    echo "time in [ ]."
    echo
    in_docker 'python3 renode/demo.py'
}

sim() {
    build
    cat <<'EOF'

Opening the simulator. You will see a "(nucleo-f446re)" prompt. Try:

  start                                  run the firmware
  pause                                  freeze it
  sysbus.spi1.imu AccelerationX -0.5     tilt: the IMU now feels -0.5 g on X ...
  sysbus.spi1.imu AccelerationZ 0.866    ... and 0.866 g on Z: pitch +30 degrees
  sysbus.spi1.imu AngularRateZ 90        spin at 90 degrees/second around Z
  sysbus.spi1.imu AngularRateZ 0         stop spinning
  sysbus.spi1.imu                        list everything you can change
  sysbus.gpioPortA.LD2 State             is the green LED on? (True/False)
  quit                                   leave

To SEE what the board sends, open a second terminal in this folder and run
  ./run.sh plot          (live roll/pitch/yaw plot)
or
  python3 host/telemetry.py tcp://localhost:3456      (as text)

EOF
    # -p: make the simulated board's USART2 (TCP port 3456 inside Docker)
    # reachable from your Mac.
    DOCKER_FLAGS="-it -p 3456:3456"
    in_docker 'renode --disable-gui --console -e "include @renode/nucleo_f446re.resc"'
}

plot() {
    # Runs on your Mac (not in Docker): it opens a window.
    if ! python3 -c "import matplotlib" >/dev/null 2>&1; then
        echo "The plot needs matplotlib: pip3 install matplotlib"
        exit 1
    fi
    echo "Connecting to the simulator on port 3456 (start it with ./run.sh sim, then type start)."
    python3 host/telemetry_plot.py tcp://localhost:3456
}

sdlogs() {
    check_docker
    if [ ! -f build/sd.img ]; then
        echo "No simulated SD card yet: run ./run.sh build (and then sim or demo)."
        exit 1
    fi
    # mcopy (from mtools) copies files out of a FAT disk image without
    # mounting it; log2csv.py turns each one into a spreadsheet-friendly CSV.
    in_docker '
        mkdir -p build/sdlogs
        for name in $(mdir -b -i build/sd.img :: | grep -i "LOG.*BIN" | xargs -n1 basename); do
            mcopy -o -i build/sd.img "::$name" build/sdlogs/
            python3 host/log2csv.py "build/sdlogs/$name" "build/sdlogs/${name%.*}.csv"
        done
    '
    echo
    echo "Copied to build/sdlogs/. The .csv files open in Numbers or Excel."
}

flash() {
    if [ ! -f build/app.bin ]; then
        echo "No build/app.bin yet: run ./run.sh build first."
        exit 1
    fi
    if ! command -v st-flash >/dev/null 2>&1; then
        echo "st-flash is not installed. On a Mac: brew install stlink"
        exit 1
    fi
    # 0x08000000 is where flash memory starts on the STM32: the chip starts
    # running from there after reset.
    st-flash --reset write build/app.bin 0x08000000
    echo
    echo "Flashed. To see the output (binary telemetry, so not with screen):"
    echo "  python3 host/telemetry_plot.py /dev/tty.usbmodem*     live plot"
    echo "  python3 host/telemetry.py /dev/tty.usbmodem*          as text"
    echo "Both need pyserial: pip3 install pyserial"
}

case "${1:-help}" in
    setup)
        if ! docker info >/dev/null 2>&1; then
            echo "Docker is not installed or not running. Install/start Docker Desktop first."
            exit 1
        fi
        setup ;;
    build) build ;;
    test)  run_tests ;;
    demo)  demo ;;
    sim)   sim ;;
    plot)  plot ;;
    sdlogs) sdlogs ;;
    flash) flash ;;
    clean) rm -rf build && echo "Deleted build/." ;;
    *)
        sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//'
        ;;
esac
