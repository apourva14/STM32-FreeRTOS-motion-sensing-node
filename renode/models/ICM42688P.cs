//
// ICM42688P.cs - A small Renode model of the TDK InvenSense ICM-42688-P IMU,
// SPI interface only. Renode does not ship a model for this chip, so this
// project carries its own; renode/nucleo_f446re.resc loads it with `include`.
//
// It exists so the firmware's SPI driver, data-ready interrupt (EXTI) and DMA
// path can be exercised before the real board arrives. It checks *logic*
// (right registers, right order, right bytes), not timing.
//
// Modelled (datasheet DS-000347, section 14 "Register map", user bank 0):
//   - SPI framing: first byte = register address, bit 7 set = read.
//     Further bytes auto-increment the address (burst read / write).
//     Chip select is GPIO input 0, active low: wire the MCU's CS pin to it.
//   - WHO_AM_I (0x75) reads 0x47.
//   - DEVICE_CONFIG (0x11) bit 0: soft reset.
//   - PWR_MGMT0 (0x4E): accel/gyro on/off.
//   - GYRO_CONFIG0 (0x4F) / ACCEL_CONFIG0 (0x50): full-scale range and
//     output data rate (ODR).
//   - INT_CONFIG (0x14): INT1 polarity and pulsed/latched mode.
//   - INT_SOURCE0 (0x65) bit 3: route "data ready" to INT1.
//   - INT_STATUS (0x2D): DATA_RDY (bit 3) and RESET_DONE (bit 4), cleared
//     when read.
//   - TEMP / ACCEL / GYRO data registers (0x1D-0x2A), big-endian, scaled
//     with the selected full-scale range.
//   - REG_BANK_SEL (0x76): other banks are accepted but not modelled.
//
// Not modelled: FIFO, APEX motion features, banks 1-4, I2C, sensor noise,
// start-up delays.
//
// Monitor usage (values are in g, deg/s and deg C):
//   sysbus.spi1.imu AccelerationX 0.5
//   sysbus.spi1.imu AngularRateZ 90
//   sysbus.spi1.imu SamplesGenerated
//
using System;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.SPI;
using Antmicro.Renode.Peripherals.Timers;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class ICM42688P : ISPIPeripheral, IGPIOReceiver
    {
        public ICM42688P(IMachine machine)
        {
            IRQ = new GPIO();
            AccelerationZ = 1.0;     // lying flat: gravity on +Z
            Temperature = 25.0;
            odrTimer = new LimitTimer(machine.ClockSource, TimerFrequencyHz, this, "odr",
                                      limit: TimerFrequencyHz / 1000, workMode: WorkMode.Periodic,
                                      enabled: false, eventEnabled: true);
            odrTimer.LimitReached += OnSampleReady;
            Reset();
        }

        // INT1 pin. Connect it to an MCU GPIO input in the .repl.
        public GPIO IRQ { get; }

        // Values the "sensor" measures. Change them from the monitor.
        public double AccelerationX { get; set; }   // g
        public double AccelerationY { get; set; }
        public double AccelerationZ { get; set; }
        public double AngularRateX { get; set; }    // deg/s
        public double AngularRateY { get; set; }
        public double AngularRateZ { get; set; }
        public double Temperature { get; set; }     // deg C

        // How many data-ready events have happened since reset (debug aid).
        public ulong SamplesGenerated { get; private set; }

        public void Reset()
        {
            lock(sync)
            {
                ResetRegisters();
                bank = 0;
                state = State.Idle;
                address = 0;
                chipSelected = false;
                SamplesGenerated = 0;
            }
        }

        // ---- SPI ---------------------------------------------------------

        public byte Transmit(byte data)
        {
            lock(sync)
            {
                if(!chipSelected)
                {
                    this.Log(LogLevel.Warning, "SPI byte 0x{0:X2} received while CS is high; ignored", data);
                    return 0;
                }
                switch(state)
                {
                    case State.Idle:
                        address = data & 0x7F;
                        state = (data & 0x80) != 0 ? State.Reading : State.Writing;
                        return 0;
                    case State.Reading:
                    {
                        var value = ReadRegister(address);
                        address = (address + 1) & 0x7F;
                        return value;
                    }
                    default:
                        WriteRegister(address, data);
                        address = (address + 1) & 0x7F;
                        return 0;
                }
            }
        }

        public void FinishTransmission()
        {
            lock(sync)
            {
                state = State.Idle;
            }
        }

        // GPIO input 0 = chip select (active low).
        public void OnGPIO(int number, bool value)
        {
            if(number != 0)
            {
                return;
            }
            var selected = !value;
            if(chipSelected && !selected)
            {
                FinishTransmission();
            }
            if(!chipSelected && selected)
            {
                lock(sync)
                {
                    state = State.Idle;
                }
            }
            chipSelected = selected;
        }

        // ---- Registers -----------------------------------------------------

        private void ResetRegisters()
        {
            Array.Clear(regs, 0, regs.Length);
            regs[GyroConfig0] = 0x06;    // +-2000 dps, 1 kHz
            regs[AccelConfig0] = 0x06;   // +-16 g, 1 kHz
            regs[IntConfig1] = 0x10;
            regs[IntSource0] = 0x10;
            regs[IntfConfig0] = 0x30;
            irqAsserted = false;
            odrTimer.Enabled = false;
            DriveIrqPin();
        }

        private byte ReadRegister(int reg)
        {
            if(bank != 0 && reg != RegBankSel)
            {
                this.Log(LogLevel.Warning, "Read of bank {0} register 0x{1:X2} (not modelled), returning 0", bank, reg);
                return 0;
            }
            if(reg >= TempData1 && reg <= GyroDataZ0)
            {
                return DataByte(reg);
            }
            switch(reg)
            {
                case WhoAmI:
                    return WhoAmIValue;
                case RegBankSel:
                    return (byte)bank;
                case IntStatus:
                {
                    var value = regs[IntStatus];
                    regs[IntStatus] = 0;         // DATA_RDY and RESET_DONE clear on read
                    if(irqAsserted)
                    {
                        irqAsserted = false;     // latched mode: reading status releases INT1
                        DriveIrqPin();
                    }
                    return value;
                }
                default:
                    return regs[reg];
            }
        }

        private void WriteRegister(int reg, byte value)
        {
            if(reg == RegBankSel)
            {
                bank = value & 0x7;
                return;
            }
            if(bank != 0)
            {
                this.Log(LogLevel.Warning, "Write 0x{0:X2} to bank {1} register 0x{2:X2} ignored (not modelled)", value, bank, reg);
                return;
            }
            if((reg >= TempData1 && reg <= GyroDataZ0) || reg == WhoAmI || reg == IntStatus)
            {
                this.Log(LogLevel.Warning, "Write to read-only register 0x{0:X2} ignored", reg);
                return;
            }

            if(reg == DeviceConfig && (value & 0x01) != 0)
            {
                this.Log(LogLevel.Info, "Soft reset");
                ResetRegisters();
                regs[IntStatus] = IntStatusResetDone;
                return;
            }

            regs[reg] = value;
            if(reg == PwrMgmt0 || reg == GyroConfig0 || reg == AccelConfig0)
            {
                UpdateSampleTimer();
            }
            else if(reg == IntConfig)
            {
                DriveIrqPin();
            }
        }

        // ---- Sampling and the data-ready interrupt -------------------------

        private void UpdateSampleTimer()
        {
            var accelOn = (regs[PwrMgmt0] & 0x3) >= 2;          // 2 = low power, 3 = low noise
            var gyroOn = ((regs[PwrMgmt0] >> 2) & 0x3) == 3;    // 3 = low noise
            if(!accelOn && !gyroOn)
            {
                odrTimer.Enabled = false;
                return;
            }
            var code = (gyroOn ? regs[GyroConfig0] : regs[AccelConfig0]) & 0x0F;
            var hz = OdrHz(code);
            if(hz <= 0)
            {
                this.Log(LogLevel.Warning, "Unsupported ODR code {0}; sampling stopped", code);
                odrTimer.Enabled = false;
                return;
            }
            odrTimer.Enabled = false;
            odrTimer.Limit = (ulong)Math.Max(1.0, Math.Round(TimerFrequencyHz / hz));
            odrTimer.Value = odrTimer.Limit;
            odrTimer.Enabled = true;
            this.Log(LogLevel.Info, "Sampling at {0} Hz", hz);
        }

        private void OnSampleReady()
        {
            lock(sync)
            {
                SamplesGenerated++;
                regs[IntStatus] |= IntStatusDataReady;
                if((regs[IntSource0] & IntSource0DrdyInt1) == 0)
                {
                    return;
                }
                if((regs[IntConfig] & IntConfigLatched) != 0)
                {
                    irqAsserted = true;          // stays active until INT_STATUS is read
                    DriveIrqPin();
                }
                else
                {
                    irqAsserted = true;          // pulse: active, then inactive again
                    DriveIrqPin();
                    irqAsserted = false;
                    DriveIrqPin();
                }
            }
        }

        private void DriveIrqPin()
        {
            var activeHigh = (regs[IntConfig] & IntConfigActiveHigh) != 0;
            IRQ.Set(activeHigh ? irqAsserted : !irqAsserted);
        }

        private byte DataByte(int reg)
        {
            var index = reg - TempData1;     // 0..13: TEMP, AX, AY, AZ, GX, GY, GZ (high byte first)
            var word = index / 2;
            short raw;
            if(word == 0)
            {
                raw = Saturate((Temperature - 25.0) * 132.48);
            }
            else if(word <= 3)
            {
                var lsbPerG = AccelLsbPerG[(regs[AccelConfig0] >> 5) & 0x3];
                var g = word == 1 ? AccelerationX : (word == 2 ? AccelerationY : AccelerationZ);
                raw = Saturate(g * lsbPerG);
            }
            else
            {
                var lsbPerDps = GyroLsbPerDps[(regs[GyroConfig0] >> 5) & 0x7];
                var dps = word == 4 ? AngularRateX : (word == 5 ? AngularRateY : AngularRateZ);
                raw = Saturate(dps * lsbPerDps);
            }
            return (index % 2 == 0) ? (byte)((ushort)raw >> 8) : (byte)(raw & 0xFF);
        }

        private static short Saturate(double value)
        {
            var rounded = Math.Round(value);
            if(rounded > short.MaxValue)
            {
                return short.MaxValue;
            }
            if(rounded < short.MinValue)
            {
                return short.MinValue;
            }
            return (short)rounded;
        }

        private static double OdrHz(int code)
        {
            switch(code)
            {
                case 1: return 32000;
                case 2: return 16000;
                case 3: return 8000;
                case 4: return 4000;
                case 5: return 2000;
                case 6: return 1000;
                case 7: return 200;
                case 8: return 100;
                case 9: return 50;
                case 10: return 25;
                case 11: return 12.5;
                case 15: return 500;
                default: return 0;
            }
        }

        private readonly object sync = new object();
        private readonly byte[] regs = new byte[128];
        private readonly LimitTimer odrTimer;
        private int bank;
        private int address;
        private State state;
        private bool chipSelected;
        private bool irqAsserted;

        private const long TimerFrequencyHz = 1000000;
        private const byte WhoAmIValue = 0x47;

        // Bank 0 register addresses
        private const int DeviceConfig = 0x11;
        private const int IntConfig = 0x14;
        private const int TempData1 = 0x1D;
        private const int GyroDataZ0 = 0x2A;
        private const int IntStatus = 0x2D;
        private const int IntfConfig0 = 0x4C;
        private const int PwrMgmt0 = 0x4E;
        private const int GyroConfig0 = 0x4F;
        private const int AccelConfig0 = 0x50;
        private const int IntConfig1 = 0x64;
        private const int IntSource0 = 0x65;
        private const int WhoAmI = 0x75;
        private const int RegBankSel = 0x76;

        private const byte IntConfigActiveHigh = 0x01;
        private const byte IntConfigLatched = 0x04;
        private const byte IntStatusDataReady = 0x08;
        private const byte IntStatusResetDone = 0x10;
        private const byte IntSource0DrdyInt1 = 0x08;

        // LSB per unit for each full-scale setting (FS_SEL 0 = largest range)
        private static readonly double[] AccelLsbPerG = { 2048, 4096, 8192, 16384 };
        private static readonly double[] GyroLsbPerDps = { 16.4, 32.8, 65.5, 131, 262, 524.3, 1048.6, 2097.2 };

        private enum State
        {
            Idle,
            Reading,
            Writing,
        }
    }
}
