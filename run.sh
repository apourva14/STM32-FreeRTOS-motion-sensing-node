#!/bin/sh
# run.sh - One command for everything. Run it from the project folder.
#
#   ./run.sh setup    make the Docker image with all the tools (once, ~5-10 min)
#   ./run.sh build    compile the firmware -> build/app.elf and build/app.bin
#   ./run.sh test     build, then run the automated simulation tests
#   ./run.sh demo     build, then show a guided simulation (no typing needed)
#   ./run.sh sim      build, then open the simulator so you can try it yourself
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
    '
    echo
    echo "Built build/app.elf (for the simulator and debugger) and build/app.bin (for flashing)."
}

run_tests() {
    build
    echo
    echo "Running the simulation tests (renode/phase1.robot), about a minute..."
    # The full output is long; show one line per test. The detailed report
    # (open it in a web browser) goes to build/test-results/log.html.
    in_docker '
        renode-test renode/phase1.robot -r build/test-results > build/test-results.txt 2>&1
        status=$?
        grep -E "Finished test|Tests finished" build/test-results.txt \
            | sed -e "s/.*Finished test .phase1\.//" -e "s/. in [0-9.]* seconds with status/  ->/" \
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
    echo "Starting the guided demo (renode/demo.resc)..."
    echo "Lines starting with '>>' are explanations. The others are exactly what"
    echo "the firmware prints on its serial port, with the simulated time in [ ]."
    echo
    # Renode prints a lot of log lines. Keep only two kinds:
    #   "Script: ..."  the captions from demo.resc          -> ">> ..."
    #   "usart2: ..."  the text the firmware sent on USART2  -> "[time] text"
    in_docker '
        renode --disable-gui --console -e "include @renode/demo.resc; quit" 2>&1 \
          | sed -n -E \
              -e "s/.*\[INFO\] Script: (.*)/\n>> \1/p" \
              -e "s/.*usart2: \[host:[^|]*\|virt: *([^ ]+)[^]]*\] (.+)$/   [\1] \2/p"
    '
}

sim() {
    build
    cat <<'EOF'

Opening the simulator. You will see a "(nucleo-f446re)" prompt. Try:

  start                                  run the firmware
  pause                                  freeze it
  sysbus.spi1.imu AccelerationX 0.5      tilt: the IMU now feels 0.5 g on X
  sysbus.spi1.imu AngularRateZ 90        spin at 90 degrees/second around Z
  sysbus.spi1.imu                        list everything you can change
  sysbus.gpioPortA.LD2 State             is the green LED on? (True/False)
  quit                                   leave

What the firmware prints appears as lines containing "usart2:".

EOF
    DOCKER_FLAGS="-it"
    in_docker 'renode --disable-gui --console -e "include @renode/nucleo_f446re.resc"'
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
    echo "Flashed. To see the output: screen /dev/tty.usbmodem* 115200   (quit: Ctrl-A then K)"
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
    flash) flash ;;
    clean) rm -rf build && echo "Deleted build/." ;;
    *)
        sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'
        ;;
esac
