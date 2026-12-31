"""VL53L0X time-of-flight sensor driver for fifi (MicroPython).

Port of Pololu's VL53L0X Arduino library (MIT): init with SPAD + reference calibration,
single-shot or continuous ranging, address change. Several sensors share one bus: hold all XSHUT low,
then wake them one at a time and move each to its own address before the next wakes.
"""
import time

SYSRANGE_START = 0x00
SYSTEM_SEQUENCE_CONFIG = 0x01
SYSTEM_INTERRUPT_CONFIG_GPIO = 0x0A
SYSTEM_INTERRUPT_CLEAR = 0x0B
RESULT_INTERRUPT_STATUS = 0x13
RESULT_RANGE_STATUS = 0x14
FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT = 0x44
MSRC_CONFIG_TIMEOUT_MACROP = 0x46
PRE_RANGE_CONFIG_VCSEL_PERIOD = 0x50
PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI = 0x51
MSRC_CONFIG_CONTROL = 0x60
FINAL_RANGE_CONFIG_VCSEL_PERIOD = 0x70
FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI = 0x71
GPIO_HV_MUX_ACTIVE_HIGH = 0x84
VHV_CONFIG_PAD_SCL_SDA__EXTSUP_HV = 0x89
I2C_SLAVE_DEVICE_ADDRESS = 0x8A
DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD = 0x4E
DYNAMIC_SPAD_REF_EN_START_OFFSET = 0x4F
GLOBAL_CONFIG_SPAD_ENABLES_REF_0 = 0xB0
GLOBAL_CONFIG_REF_EN_START_SELECT = 0xB6
IDENTIFICATION_MODEL_ID = 0xC0   # reads 0xEE

DEFAULT_ADDR = 0x29
OUT_OF_RANGE = 8190              # the sensor reports 8190 / 8191 when nothing is in range

# ST's default tuning settings (Pololu: "DefaultTuningSettings from vl53l0x_tuning.h")
_TUNING = (
    (0xFF, 0x01), (0x00, 0x00), (0xFF, 0x00), (0x09, 0x00), (0x10, 0x00), (0x11, 0x00),
    (0x24, 0x01), (0x25, 0xFF), (0x75, 0x00), (0xFF, 0x01), (0x4E, 0x2C), (0x48, 0x00),
    (0x30, 0x20), (0xFF, 0x00), (0x30, 0x09), (0x54, 0x00), (0x31, 0x04), (0x32, 0x03),
    (0x40, 0x83), (0x46, 0x25), (0x60, 0x00), (0x27, 0x00), (0x50, 0x06), (0x51, 0x00),
    (0x52, 0x96), (0x56, 0x08), (0x57, 0x30), (0x61, 0x00), (0x62, 0x00), (0x64, 0x00),
    (0x65, 0x00), (0x66, 0xA0), (0xFF, 0x01), (0x22, 0x32), (0x47, 0x14), (0x49, 0xFF),
    (0x4A, 0x00), (0xFF, 0x00), (0x7A, 0x0A), (0x7B, 0x00), (0x78, 0x21), (0xFF, 0x01),
    (0x23, 0x34), (0x42, 0x00), (0x44, 0xFF), (0x45, 0x26), (0x46, 0x05), (0x40, 0x40),
    (0x0E, 0x06), (0x20, 0x1A), (0x43, 0x40), (0xFF, 0x00), (0x34, 0x03), (0x35, 0x44),
    (0xFF, 0x01), (0x31, 0x04), (0x4B, 0x09), (0x4C, 0x05), (0x4D, 0x04), (0xFF, 0x00),
    (0x44, 0x00), (0x45, 0x20), (0x47, 0x08), (0x48, 0x28), (0x67, 0x00), (0x70, 0x04),
    (0x71, 0x01), (0x72, 0xFE), (0x76, 0x00), (0x77, 0x00), (0xFF, 0x01), (0x0D, 0x01),
    (0xFF, 0x00), (0x80, 0x01), (0x01, 0xF8), (0xFF, 0x01), (0x8E, 0x01), (0x00, 0x01),
    (0xFF, 0x00), (0x80, 0x00),
)


def _decode_timeout(v):
    return ((v & 0xFF) << ((v >> 8) & 0xFF)) + 1


def _encode_timeout(mclks):
    if mclks <= 0:
        return 0
    ls, ms = mclks - 1, 0
    while ls & 0xFFFFFF00:
        ls >>= 1
        ms += 1
    return (ms << 8) | (ls & 0xFF)


def _macro_period_ns(pclks):
    return (2304 * pclks * 1655 + 500) // 1000


def _mclks_to_us(mclks, pclks):
    return (mclks * _macro_period_ns(pclks) + 500) // 1000


def _us_to_mclks(us, pclks):
    mp = _macro_period_ns(pclks)
    return (us * 1000 + mp // 2) // mp


class VL53L0X:
    def __init__(self, i2c, addr=DEFAULT_ADDR, timeout_ms=200):
        self.i2c = i2c
        self.addr = addr
        self.timeout_ms = timeout_ms
        self.stop_variable = 0
        self.mark = 11                           # what the sensor says about poll_mm()'s last reading (ST: "device range status"): 11 = good,
                                                 # 4 = hardly anything came back, 6 / 9 = echo from too far off, 8 / 10 = too close to measure

    # ---- register access
    def _w(self, reg, val):
        self.i2c.writeto_mem(self.addr, reg, bytes((val & 0xFF,)))

    def _r(self, reg):
        return self.i2c.readfrom_mem(self.addr, reg, 1)[0]

    def _w16(self, reg, val):
        self.i2c.writeto_mem(self.addr, reg, bytes(((val >> 8) & 0xFF, val & 0xFF)))

    def _r16(self, reg):
        d = self.i2c.readfrom_mem(self.addr, reg, 2)
        return (d[0] << 8) | d[1]

    def _seq(self, pairs):
        for reg, val in pairs:
            self._w(reg, val)

    def _wait(self, done, what):
        t0 = time.ticks_ms()
        while not done():
            if time.ticks_diff(time.ticks_ms(), t0) > self.timeout_ms:
                raise OSError("VL53L0X 0x%02x timeout: %s" % (self.addr, what))

    # ---- setup
    def set_address(self, new_addr):
        self._w(I2C_SLAVE_DEVICE_ADDRESS, new_addr & 0x7F)
        self.addr = new_addr

    def init(self, io_2v8=True):
        if self._r(IDENTIFICATION_MODEL_ID) != 0xEE:
            raise OSError("0x%02x is not a VL53L0X" % self.addr)
        if io_2v8:
            self._w(VHV_CONFIG_PAD_SCL_SDA__EXTSUP_HV, self._r(VHV_CONFIG_PAD_SCL_SDA__EXTSUP_HV) | 0x01)
        # standard I2C mode, read the stop variable
        self._seq(((0x88, 0x00), (0x80, 0x01), (0xFF, 0x01), (0x00, 0x00)))
        self.stop_variable = self._r(0x91)
        self._seq(((0x00, 0x01), (0xFF, 0x00), (0x80, 0x00)))
        # disable the MSRC and pre-range signal-rate limit checks; final range limit 0.25 MCPS
        self._w(MSRC_CONFIG_CONTROL, self._r(MSRC_CONFIG_CONTROL) | 0x12)
        self._w16(FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT, int(0.25 * (1 << 7)))
        self._w(SYSTEM_SEQUENCE_CONFIG, 0xFF)

        # reference SPADs
        count, aperture = self._spad_info()
        spad_map = bytearray(self.i2c.readfrom_mem(self.addr, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, 6))
        self._seq(((0xFF, 0x01), (DYNAMIC_SPAD_REF_EN_START_OFFSET, 0x00),
                   (DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD, 0x2C), (0xFF, 0x00),
                   (GLOBAL_CONFIG_REF_EN_START_SELECT, 0xB4)))
        first = 12 if aperture else 0
        enabled = 0
        for i in range(48):
            if i < first or enabled == count:
                spad_map[i // 8] &= ~(1 << (i % 8)) & 0xFF
            elif (spad_map[i // 8] >> (i % 8)) & 1:
                enabled += 1
        self.i2c.writeto_mem(self.addr, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, spad_map)

        self._seq(_TUNING)

        # "new sample ready" interrupt, active low (we poll it)
        self._w(SYSTEM_INTERRUPT_CONFIG_GPIO, 0x04)
        self._w(GPIO_HV_MUX_ACTIVE_HIGH, self._r(GPIO_HV_MUX_ACTIVE_HIGH) & ~0x10 & 0xFF)
        self._w(SYSTEM_INTERRUPT_CLEAR, 0x01)

        budget = self.get_timing_budget_us()
        self._w(SYSTEM_SEQUENCE_CONFIG, 0xE8)   # no MSRC / TCC by default
        self.set_timing_budget_us(budget)

        # reference calibration (VHV, then phase)
        self._w(SYSTEM_SEQUENCE_CONFIG, 0x01)
        self._single_ref_cal(0x40)
        self._w(SYSTEM_SEQUENCE_CONFIG, 0x02)
        self._single_ref_cal(0x00)
        self._w(SYSTEM_SEQUENCE_CONFIG, 0xE8)

    def _spad_info(self):
        self._seq(((0x80, 0x01), (0xFF, 0x01), (0x00, 0x00), (0xFF, 0x06)))
        self._w(0x83, self._r(0x83) | 0x04)
        self._seq(((0xFF, 0x07), (0x81, 0x01), (0x80, 0x01), (0x94, 0x6B), (0x83, 0x00)))
        self._wait(lambda: self._r(0x83) != 0x00, "SPAD info")
        self._w(0x83, 0x01)
        tmp = self._r(0x92)
        self._seq(((0x81, 0x00), (0xFF, 0x06)))
        self._w(0x83, self._r(0x83) & ~0x04 & 0xFF)
        self._seq(((0xFF, 0x01), (0x00, 0x01), (0xFF, 0x00), (0x80, 0x00)))
        return tmp & 0x7F, (tmp >> 7) & 0x01

    def _single_ref_cal(self, vhv_init_byte):
        self._w(SYSRANGE_START, 0x01 | vhv_init_byte)
        self._wait(lambda: self._r(RESULT_INTERRUPT_STATUS) & 0x07, "ref calibration")
        self._w(SYSTEM_INTERRUPT_CLEAR, 0x01)
        self._w(SYSRANGE_START, 0x00)

    # ---- timing budget (how long one measurement takes; default ~33 ms)
    def _steps(self):
        sc = self._r(SYSTEM_SEQUENCE_CONFIG)
        en = {"tcc": (sc >> 4) & 1, "dss": (sc >> 3) & 1, "msrc": (sc >> 2) & 1,
              "pre": (sc >> 6) & 1, "final": (sc >> 7) & 1}
        pre_p = (self._r(PRE_RANGE_CONFIG_VCSEL_PERIOD) + 1) << 1
        msrc_mclks = self._r(MSRC_CONFIG_TIMEOUT_MACROP) + 1
        pre_mclks = _decode_timeout(self._r16(PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI))
        fin_p = (self._r(FINAL_RANGE_CONFIG_VCSEL_PERIOD) + 1) << 1
        fin_mclks = _decode_timeout(self._r16(FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI))
        if en["pre"]:
            fin_mclks -= pre_mclks
        t = {"msrc_us": _mclks_to_us(msrc_mclks, pre_p), "pre_us": _mclks_to_us(pre_mclks, pre_p),
             "pre_mclks": pre_mclks, "fin_p": fin_p, "fin_us": _mclks_to_us(fin_mclks, fin_p)}
        return en, t

    def _used_us(self, en, t, start):
        used = start + 960
        if en["tcc"]:
            used += t["msrc_us"] + 590
        if en["dss"]:
            used += 2 * (t["msrc_us"] + 690)
        elif en["msrc"]:
            used += t["msrc_us"] + 660
        if en["pre"]:
            used += t["pre_us"] + 660
        return used

    def get_timing_budget_us(self):
        en, t = self._steps()
        b = self._used_us(en, t, 1910)
        if en["final"]:
            b += t["fin_us"] + 550
        return b

    def set_timing_budget_us(self, budget_us):
        if budget_us < 20000:
            raise ValueError("timing budget under 20 ms")
        en, t = self._steps()
        used = self._used_us(en, t, 1320)
        if en["final"]:
            used += 550
            if used > budget_us:
                raise ValueError("timing budget too short")
            mclks = _us_to_mclks(budget_us - used, t["fin_p"])
            if en["pre"]:
                mclks += t["pre_mclks"]
            self._w16(FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI, _encode_timeout(mclks))

    # ---- ranging
    def range_mm(self):
        """One measurement (~33 ms). Returns mm; >= OUT_OF_RANGE means nothing seen."""
        self._seq(((0x80, 0x01), (0xFF, 0x01), (0x00, 0x00), (0x91, self.stop_variable),
                   (0x00, 0x01), (0xFF, 0x00), (0x80, 0x00), (SYSRANGE_START, 0x01)))
        self._wait(lambda: not (self._r(SYSRANGE_START) & 0x01), "start")
        self._wait(lambda: self._r(RESULT_INTERRUPT_STATUS) & 0x07, "range")
        mm = self._r16(RESULT_RANGE_STATUS + 10)
        self._w(SYSTEM_INTERRUPT_CLEAR, 0x01)
        return mm

    # ---- continuous (back-to-back) ranging: poll without blocking, e.g. once per 10 ms control tick
    def start_continuous(self):
        self._seq(((0x80, 0x01), (0xFF, 0x01), (0x00, 0x00), (0x91, self.stop_variable),
                   (0x00, 0x01), (0xFF, 0x00), (0x80, 0x00), (SYSRANGE_START, 0x02)))

    def stop_continuous(self):
        self._seq(((SYSRANGE_START, 0x01), (0xFF, 0x01), (0x00, 0x00), (0x91, 0x00),
                   (0x00, 0x01), (0xFF, 0x00)))

    def poll_mm(self):
        """Continuous mode: the newest reading in mm if one is ready, else None (one 1-byte read)."""
        if not (self._r(RESULT_INTERRUPT_STATUS) & 0x07):
            return None
        d = self.i2c.readfrom_mem(self.addr, RESULT_RANGE_STATUS, 12)      # its mark and the distance in one go: they belong together
        self._w(SYSTEM_INTERRUPT_CLEAR, 0x01)
        self.mark = d[0] >> 3 & 15
        return d[10] << 8 | d[11]
