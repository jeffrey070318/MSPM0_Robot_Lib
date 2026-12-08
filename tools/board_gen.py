#!/usr/bin/env python3
"""
MSPM0 声明式硬件配置生成器（纯 Python 标准库，彻底替代 TI SysConfig）。

输入:
  - board.json : 声明芯片型号、时钟、UART/I2C/PWM/GPIO 引脚与参数
  - SDK 头文件 : 自动解析 mspm0g350x.h / mspm0g351x.h 校验外设复用与 DMA 触发号
输出:
  - ti_msp_dl_config.h / ti_msp_dl_config.c
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
from pathlib import Path
from typing import Dict, List, Set, Tuple

# MSPM0G3507 / MSPM0G3519 芯片内核固定 PA/PB/PC -> IOMUX_PINCM 编号映射。
PIN_TO_PINCM: Dict[str, int] = {
    "PA0": 1,   "PA1": 2,   "PA28": 3,  "PA29": 4,  "PA30": 5,  "PA31": 6,
    "PA2": 7,   "PA3": 8,   "PA4": 9,   "PA5": 10,  "PA6": 11,  "PB0": 12,
    "PB1": 13,  "PA7": 14,  "PB2": 15,  "PB3": 16,  "PB4": 17,  "PB5": 18,
    "PA8": 19,  "PA9": 20,  "PA10": 21, "PA11": 22, "PB6": 23,  "PB7": 24,
    "PB8": 25,  "PB9": 26,  "PB10": 27, "PB11": 28, "PB12": 29, "PB13": 30,
    "PB14": 31, "PB15": 32, "PB16": 33, "PA12": 34, "PA13": 35, "PA14": 36,
    "PA15": 37, "PA16": 38, "PA17": 39, "PA18": 40, "PA19": 41, "PA20": 42,
    "PB17": 43, "PB18": 44, "PB19": 45, "PA21": 46, "PA22": 47, "PB20": 48,
    "PB21": 49, "PB22": 50, "PB23": 51, "PB24": 52, "PA23": 53, "PA24": 54,
    "PA25": 55, "PB25": 56, "PB26": 57, "PB27": 58, "PA26": 59, "PA27": 60,
    # MSPM0G3519 扩展 GPIOC（LQFP-100）
    "PC0": 61,  "PC1": 62,  "PC2": 63,  "PC3": 64,  "PC4": 65,  "PC5": 66,
    "PC6": 67,  "PC7": 68,  "PC8": 69,  "PC9": 70,  "PC10": 71, "PC11": 72,
    "PC12": 73, "PC13": 74, "PC14": 75, "PC15": 76, "PC16": 77, "PC17": 78,
    "PC18": 79, "PC19": 80, "PC20": 81, "PC21": 82, "PC22": 83, "PC23": 84,
    "PC24": 85, "PC25": 86, "PC26": 87, "PC27": 88,
}

PINCM_TO_PIN: Dict[int, str] = {v: k for k, v in PIN_TO_PINCM.items()}

MCU_SPECS = {
    "MSPM0G3507": {
        "family_header": "mspm0g350x.h",
        "config_family": "CONFIG_MSPM0G350X",
        "config_device": "CONFIG_MSPM0G3507",
        "has_gpioc": False,
        "dma_channels": 7,
    },
    "MSPM0G3519": {
        "family_header": "mspm0g351x.h",
        "config_family": "CONFIG_MSPM0G351X",
        "config_device": "CONFIG_MSPM0G3519",
        "has_gpioc": True,
        "dma_channels": 12,
    },
}


def fail(msg: str) -> None:
    print(f"[board_gen] ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def parse_pin(pin_name: str, has_gpioc: bool) -> Tuple[str, int, int]:
    m = re.fullmatch(r"P([ABC])(\d+)", pin_name.strip().upper())
    if not m:
        fail(f"无效引脚名 '{pin_name}'，格式应为 PA0 / PB22 / PC0")
    port_letter, bit = m.group(1), int(m.group(2))
    if port_letter == "C" and not has_gpioc:
        fail(f"当前主控不支持 GPIOC 引脚 '{pin_name}'")
    if pin_name not in PIN_TO_PINCM:
        fail(f"未收录的引脚 '{pin_name}'")
    return f"GPIO{port_letter}", bit, PIN_TO_PINCM[pin_name]


def parse_sdk_header(header_path: Path) -> Tuple[Dict[Tuple[int, str], str], Set[str]]:
    """从官方芯片头文件提取所有 (pincm, pf_func) -> 宏名 及 DMA 触发宏集合。"""
    if not header_path.exists():
        fail(f"找不到 SDK 芯片头文件: {header_path}")
    text = header_path.read_text(encoding="utf-8", errors="ignore")

    pf_map: Dict[Tuple[int, str], str] = {}
    for m in re.finditer(r"#define\s+(IOMUX_PINCM(\d+)_PF_([A-Z0-9_]+))\b", text):
        macro, pincm, func = m.group(1), int(m.group(2)), m.group(3)
        pf_map[(pincm, func)] = macro

    dma_trigs: Set[str] = set(
        re.findall(r"#define\s+(DMA_[A-Z0-9_]+_TRIG)\b", text)
    )
    return pf_map, dma_trigs


def resolve_pf(
    pf_map: Dict[Tuple[int, str], str], pin_name: str, pincm: int, func: str
) -> str:
    macro = pf_map.get((pincm, func))
    if macro is not None:
        return macro
    candidates = sorted(
        PINCM_TO_PIN[cm] for (cm, f) in pf_map if f == func and cm in PINCM_TO_PIN
    )
    hint = ", ".join(candidates) if candidates else "无（当前芯片无此外设功能）"
    fail(f"引脚 {pin_name} (PINCM{pincm}) 不支持功能 {func}。可用引脚: {hint}")
    return ""


def calc_uart_divisors(clock_hz: int, baud: int) -> Tuple[int, int]:
    if baud <= 0:
        fail(f"非法波特率: {baud}")
    div = clock_hz / (16.0 * baud)
    ibrd = int(div)
    fbrd = int((div - ibrd) * 64.0 + 0.5)
    if fbrd >= 64:
        ibrd += 1
        fbrd = 0
    return ibrd, fbrd


def calc_pwm_params(bus_clk_hz: int, freq_hz: int) -> Tuple[int, int, int]:
    """返回 (prescale, period_ticks, effective_clk_hz)，保证 period_ticks <= 65535。"""
    if freq_hz <= 0:
        fail(f"非法 PWM 频率: {freq_hz}")
    for prescale in range(0, 256):
        eff_clk = bus_clk_hz // (prescale + 1)
        if eff_clk * (prescale + 1) != bus_clk_hz:
            continue
        period = round(eff_clk / freq_hz)
        if 2 <= period <= 65535:
            return prescale, period, eff_clk
    fail(f"无法在 {bus_clk_hz} Hz 下合成 {freq_hz} Hz PWM")
    return 0, 1000, bus_clk_hz


def claim_pin(used: Dict[str, str], pin_name: str, owner: str) -> None:
    if pin_name in used:
        fail(f"引脚冲突: {pin_name} 同时被 '{used[pin_name]}' 和 '{owner}' 占用")
    used[pin_name] = owner


def generate(board_json_path: Path, sdk_dir: Path, out_dir: Path, mcu_override: str | None) -> None:
    cfg = json.loads(board_json_path.read_text(encoding="utf-8"))
    mcu = (mcu_override or cfg.get("mcu", "MSPM0G3507")).strip().upper()
    if mcu not in MCU_SPECS:
        fail(f"不支持的主控型号 '{mcu}'，可选: {', '.join(MCU_SPECS)}")
    spec = MCU_SPECS[mcu]
    has_gpioc = spec["has_gpioc"]

    cpu_mhz = int(cfg.get("cpu_mhz", 80))
    if cpu_mhz not in (32, 80):
        fail(f"当前仅支持 cpu_mhz 为 32 或 80，收到: {cpu_mhz}")
    cpu_hz = cpu_mhz * 1_000_000
    ulp_hz = cpu_hz // 2 if cpu_mhz == 80 else cpu_hz

    header_path = sdk_dir / "source" / "ti" / "devices" / "msp" / "m0p" / spec["family_header"]
    pf_map, dma_trigs = parse_sdk_header(header_path)

    used_pins: Dict[str, str] = {"PA19": "SWDIO", "PA20": "SWCLK"}
    dma_next = 0

    h_lines: List[str] = [
        "/* 由 tools/board_gen.py 根据 board.json 自动生成，请勿手工修改。 */",
        "#ifndef ti_msp_dl_config_h",
        "#define ti_msp_dl_config_h",
        "",
        f"#define {spec['config_family']}",
        f"#define {spec['config_device']}",
        "",
        "#define SYSCONFIG_WEAK __attribute__((weak))",
        "",
        "#include <ti/devices/msp/msp.h>",
        "#include <ti/driverlib/driverlib.h>",
        "#include <ti/driverlib/m0p/dl_core.h>",
        "",
        "#ifdef __cplusplus",
        'extern "C" {',
        "#endif",
        "",
        "#define POWER_STARTUP_DELAY (16)",
        f"#define CPUCLK_FREQ         {cpu_hz}",
        "#define FLOAT_TO_INT_SCALE  (1000U)",
        "#define FCC_EXPECTED_RATIO  2500",
        "#define FCC_UPPER_BOUND     (FCC_EXPECTED_RATIO * (1 + 0.003))",
        "#define FCC_LOWER_BOUND     (FCC_EXPECTED_RATIO * (1 - 0.003))",
        "",
    ]

    c_power_reset: List[str] = ["    DL_GPIO_reset(GPIOA);", "    DL_GPIO_reset(GPIOB);"]
    c_power_en: List[str] = ["    DL_GPIO_enablePower(GPIOA);", "    DL_GPIO_enablePower(GPIOB);"]
    if has_gpioc:
        c_power_reset.append("    DL_GPIO_reset(GPIOC);")
        c_power_en.append("    DL_GPIO_enablePower(GPIOC);")

    c_gpio_init: List[str] = []
    c_periph_inits: List[str] = []
    c_init_calls: List[str] = []
    c_dma_inits: List[str] = []
    reset_done: Set[str] = set()

    # 1. PWM 配置（按物理定时器分组初始化）
    pwm_cfg = cfg.get("pwm", {})
    pwm_groups: Dict[str, Dict] = {}
    for name, item in pwm_cfg.items():
        inst = item["inst"].upper()
        ch = int(item["ch"])
        pin = item["pin"].upper()
        freq = int(item["freq_hz"])
        count_up = bool(item.get("count_up", freq <= 200))
        claim_pin(used_pins, pin, f"PWM:{name}")
        port, bit, pincm = parse_pin(pin, has_gpioc)
        pf_macro = resolve_pf(pf_map, pin, pincm, f"{inst}_CCP{ch}")
        prescale, period, eff_clk = calc_pwm_params(cpu_hz, freq)

        grp = pwm_groups.setdefault(
            inst,
            {
                "logical": name,
                "prescale": prescale,
                "period": period,
                "eff_clk": eff_clk,
                "count_up": count_up,
                "channels": [],
            },
        )
        if grp["period"] != period or grp["prescale"] != prescale:
            fail(f"共享定时器 {inst} 的 PWM 频率必须一致（冲突项: {name}）")
        grp["channels"].append((name, ch, port, bit, pincm, pf_macro))

        # 导出与 bsp_board.c 兼容的宏名
        if name in ("MOTOR_L", "MOTOR_R"):
            c_idx = 0 if name == "MOTOR_L" else 1
            if "MOTOR_PWM" not in reset_done:
                h_lines += [
                    f"#define MOTOR_PWM_INST          {inst}",
                    f"#define MOTOR_PWM_INST_CLK_FREQ {eff_clk}",
                ]
                reset_done.add("MOTOR_PWM")
            h_lines += [
                f"#define GPIO_MOTOR_PWM_C{c_idx}_PORT       {port}",
                f"#define GPIO_MOTOR_PWM_C{c_idx}_PIN        DL_GPIO_PIN_{bit}",
                f"#define GPIO_MOTOR_PWM_C{c_idx}_IDX        DL_TIMER_CC_{ch}_INDEX",
            ]
        elif name in ("SERVO_1", "SERVO_2"):
            sname = f"SERVO_PWM_{name[-1]}"
            h_lines += [
                f"#define {sname}_INST          {inst}",
                f"#define {sname}_INST_CLK_FREQ {eff_clk}",
                f"#define GPIO_{sname}_C0_PORT  {port}",
                f"#define GPIO_{sname}_C0_PIN   DL_GPIO_PIN_{bit}",
                f"#define GPIO_{sname}_C0_IDX   DL_TIMER_CC_{ch}_INDEX",
            ]
        else:
            h_lines += [
                f"#define {name}_INST          {inst}",
                f"#define {name}_INST_CLK_FREQ {eff_clk}",
                f"#define GPIO_{name}_PORT     {port}",
                f"#define GPIO_{name}_PIN      DL_GPIO_PIN_{bit}",
                f"#define GPIO_{name}_IDX      DL_TIMER_CC_{ch}_INDEX",
            ]

    for inst, grp in pwm_groups.items():
        is_tima = inst.startswith("TIMA")
        api = "DL_TimerA" if is_tima else "DL_TimerG"
        c_power_reset.append(f"    {api}_reset({inst});")
        c_power_en.append(f"    {api}_enablePower({inst});")

        mode = "DL_TIMER_PWM_MODE_EDGE_ALIGN_UP" if grp["count_up"] else "DL_TIMER_PWM_MODE_EDGE_ALIGN"
        init_cc = "0" if grp["count_up"] else str(grp["period"])
        ccp_masks = " | ".join(f"DL_TIMER_CC{ch}_OUTPUT" for (_, ch, _, _, _, _) in grp["channels"])

        fn_name = f"SYSCFG_DL_PWM_{inst}_init"
        c_init_calls.append(f"    {fn_name}();")
        ch_lines = []
        for (_, ch, port, bit, pincm, pf_macro) in grp["channels"]:
            c_gpio_init += [
                f"    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM{pincm}, {pf_macro});",
                f"    DL_GPIO_enableOutput({port}, DL_GPIO_PIN_{bit});",
            ]
            ch_lines += [
                f"    {api}_setCaptureCompareOutCtl({inst}, DL_TIMER_CC_OCTL_INIT_VAL_LOW,",
                f"        DL_TIMER_CC_OCTL_INV_OUT_DISABLED, DL_TIMER_CC_OCTL_SRC_FUNCVAL,",
                f"        DL_TIMER_CC_{ch}_INDEX);",
                f"    {api}_setCaptCompUpdateMethod({inst}, DL_TIMER_CC_UPDATE_METHOD_IMMEDIATE, DL_TIMER_CC_{ch}_INDEX);",
                f"    {api}_setCaptureCompareValue({inst}, {init_cc}, DL_TIMER_CC_{ch}_INDEX);",
            ]

        c_periph_inits.append(
            "\n".join(
                [
                    f"static void {fn_name}(void)",
                    "{",
                    f"    static const {api}_ClockConfig clk_cfg = {{",
                    "        .clockSel = DL_TIMER_CLOCK_BUSCLK,",
                    "        .divideRatio = DL_TIMER_CLOCK_DIVIDE_1,",
                    f"        .prescale = {grp['prescale']}U,",
                    "    };",
                    f"    static const {api}_PWMConfig pwm_cfg = {{",
                    f"        .pwmMode = {mode},",
                    f"        .period = {grp['period']}U,",
                    f"        .isTimerWithFourCC = {'true' if is_tima else 'false'},",
                    "        .startTimer = DL_TIMER_STOP,",
                    "    };",
                    f"    {api}_setClockConfig({inst}, ({api}_ClockConfig *) &clk_cfg);",
                    f"    {api}_initPWMMode({inst}, ({api}_PWMConfig *) &pwm_cfg);",
                    f"    {api}_setCounterControl({inst}, DL_TIMER_CZC_CCCTL0_ZCOND, DL_TIMER_CAC_CCCTL0_ACOND, DL_TIMER_CLC_CCCTL0_LCOND);",
                    *ch_lines,
                    f"    {api}_enableClock({inst});",
                    f"    {api}_setCCPDirection({inst}, {ccp_masks});",
                    "}",
                ]
            )
        )

    # 2. I2C 配置
    for name, item in cfg.get("i2c", {}).items():
        inst = item["inst"].upper()
        scl_pin = item["scl"].upper()
        sda_pin = item["sda"].upper()
        speed_hz = int(item.get("speed_hz", 100000))
        pull_up = bool(item.get("pull_up", False))
        claim_pin(used_pins, scl_pin, f"I2C:{name}:SCL")
        claim_pin(used_pins, sda_pin, f"I2C:{name}:SDA")
        _, _, scl_cm = parse_pin(scl_pin, has_gpioc)
        _, _, sda_cm = parse_pin(sda_pin, has_gpioc)
        scl_pf = resolve_pf(pf_map, scl_pin, scl_cm, f"{inst}_SCL")
        sda_pf = resolve_pf(pf_map, sda_pin, sda_cm, f"{inst}_SDA")
        tpr = max(1, round(ulp_hz / (10.0 * speed_hz)) - 1)
        resistor = "DL_GPIO_RESISTOR_PULL_UP" if pull_up else "DL_GPIO_RESISTOR_NONE"

        h_lines += [
            f"#define {name}_INST         {inst}",
            f"#define {name}_BUS_SPEED_HZ {speed_hz}",
        ]
        i2c_id_map = {
            "OLED_I2C": "BSP_I2C_OLED",
            "MPU_I2C": "BSP_I2C_SENSOR",
            "AUX_I2C": "BSP_I2C_AUX",
        }
        roles = item.get("role", [])
        if isinstance(roles, str):
            roles = [roles]
        for role in roles:
            if name in i2c_id_map:
                h_lines.append(
                    f"#define BOARD_ROLE_{role.strip().upper()}_I2C_ID {i2c_id_map[name]}"
                )
        c_power_reset.append(f"    DL_I2C_reset({inst});")
        c_power_en.append(f"    DL_I2C_enablePower({inst});")
        c_gpio_init += [
            f"    DL_GPIO_initPeripheralInputFunctionFeatures(IOMUX_PINCM{sda_cm}, {sda_pf},",
            f"        DL_GPIO_INVERSION_DISABLE, {resistor}, DL_GPIO_HYSTERESIS_DISABLE, DL_GPIO_WAKEUP_DISABLE);",
            f"    DL_GPIO_initPeripheralInputFunctionFeatures(IOMUX_PINCM{scl_cm}, {scl_pf},",
            f"        DL_GPIO_INVERSION_DISABLE, {resistor}, DL_GPIO_HYSTERESIS_DISABLE, DL_GPIO_WAKEUP_DISABLE);",
            f"    DL_GPIO_enableHiZ(IOMUX_PINCM{sda_cm});",
            f"    DL_GPIO_enableHiZ(IOMUX_PINCM{scl_cm});",
        ]
        fn_name = f"SYSCFG_DL_{name}_init"
        c_init_calls.append(f"    {fn_name}();")
        c_periph_inits.append(
            "\n".join(
                [
                    f"static void {fn_name}(void)",
                    "{",
                    "    static const DL_I2C_ClockConfig clk_cfg = {",
                    "        .clockSel = DL_I2C_CLOCK_BUSCLK,",
                    "        .divideRatio = DL_I2C_CLOCK_DIVIDE_1,",
                    "    };",
                    f"    DL_I2C_setClockConfig({inst}, (DL_I2C_ClockConfig *) &clk_cfg);",
                    f"    DL_I2C_setAnalogGlitchFilterPulseWidth({inst}, DL_I2C_ANALOG_GLITCH_FILTER_WIDTH_50NS);",
                    f"    DL_I2C_enableAnalogGlitchFilter({inst});",
                    f"    DL_I2C_resetControllerTransfer({inst});",
                    f"    DL_I2C_setTimerPeriod({inst}, {tpr}U);",
                    f"    DL_I2C_setControllerTXFIFOThreshold({inst}, DL_I2C_TX_FIFO_LEVEL_EMPTY);",
                    f"    DL_I2C_setControllerRXFIFOThreshold({inst}, DL_I2C_RX_FIFO_LEVEL_BYTES_1);",
                    f"    DL_I2C_enableControllerClockStretching({inst});",
                    f"    DL_I2C_enableController({inst});",
                    "}",
                ]
            )
        )

    # 3. UART + 自动 DMA 分配
    uart_idx_map = {"UART1": 0, "UART2": 2, "UART3": 4, "UART4": 6, "UART5": 8, "UART6": 10}
    for name, item in cfg.get("uart", {}).items():
        inst = item["inst"].upper()
        tx_pin = item["tx"].upper()
        rx_pin = item["rx"].upper()
        baud = int(item.get("baud", 115200))
        claim_pin(used_pins, tx_pin, f"UART:{name}:TX")
        claim_pin(used_pins, rx_pin, f"UART:{name}:RX")
        _, _, tx_cm = parse_pin(tx_pin, has_gpioc)
        _, _, rx_cm = parse_pin(rx_pin, has_gpioc)
        tx_pf = resolve_pf(pf_map, tx_pin, tx_cm, f"{inst}_TX")
        rx_pf = resolve_pf(pf_map, rx_pin, rx_cm, f"{inst}_RX")

        rx_trig = f"DMA_{inst}_RX_TRIG"
        tx_trig = f"DMA_{inst}_TX_TRIG"
        if rx_trig not in dma_trigs or tx_trig not in dma_trigs:
            fail(f"芯片 {mcu} 头文件中缺少 {rx_trig} / {tx_trig}")

        if dma_next + 2 > spec["dma_channels"]:
            fail(f"DMA 通道耗尽：{mcu} 最多 {spec['dma_channels']} 个通道")
        rx_ch = dma_next
        tx_ch = dma_next + 1
        dma_next += 2

        dma_base = uart_idx_map.get(name, rx_ch)
        ibrd, fbrd = calc_uart_divisors(ulp_hz, baud)

        h_lines += [
            f"#define {name}_INST             {inst}",
            f"#define {name}_INST_IRQHandler  {inst}_IRQHandler",
            f"#define {name}_INST_INT_IRQN    {inst}_INT_IRQn",
            f"#define DMA_CH{dma_base}_CHAN_ID       ({rx_ch}U)",
            f"#define DMA_CH{dma_base + 1}_CHAN_ID       ({tx_ch}U)",
        ]
        uart_bsp_map = {
            "UART1": "BSP_UART_1",
            "UART2": "BSP_UART_2",
            "UART3": "BSP_UART_3",
            "UART4": "BSP_UART_4",
            "UART5": "BSP_UART_5",
            "UART6": "BSP_UART_6",
        }
        roles = item.get("role", [])
        if isinstance(roles, str):
            roles = [roles]
        for role in roles:
            if name in uart_bsp_map:
                h_lines.append(
                    f"#define BOARD_ROLE_{role.strip().upper()}_UART_ID {uart_bsp_map[name]}"
                )
        c_power_reset.append(f"    DL_UART_Main_reset({inst});")
        c_power_en.append(f"    DL_UART_Main_enablePower({inst});")
        c_gpio_init += [
            f"    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM{tx_cm}, {tx_pf});",
            f"    DL_GPIO_initPeripheralInputFunction(IOMUX_PINCM{rx_cm}, {rx_pf});",
        ]
        fn_name = f"SYSCFG_DL_{name}_init"
        c_init_calls.append(f"    {fn_name}();")
        c_periph_inits.append(
            "\n".join(
                [
                    f"static void {fn_name}(void)",
                    "{",
                    "    static const DL_UART_Main_ClockConfig clk_cfg = {",
                    "        .clockSel = DL_UART_MAIN_CLOCK_BUSCLK,",
                    "        .divideRatio = DL_UART_MAIN_CLOCK_DIVIDE_RATIO_1,",
                    "    };",
                    "    static const DL_UART_Main_Config uart_cfg = {",
                    "        .mode = DL_UART_MAIN_MODE_NORMAL,",
                    "        .direction = DL_UART_MAIN_DIRECTION_TX_RX,",
                    "        .flowControl = DL_UART_MAIN_FLOW_CONTROL_NONE,",
                    "        .parity = DL_UART_MAIN_PARITY_NONE,",
                    "        .wordLength = DL_UART_MAIN_WORD_LENGTH_8_BITS,",
                    "        .stopBits = DL_UART_MAIN_STOP_BITS_ONE,",
                    "    };",
                    f"    DL_UART_Main_setClockConfig({inst}, (DL_UART_Main_ClockConfig *) &clk_cfg);",
                    f"    DL_UART_Main_init({inst}, (DL_UART_Main_Config *) &uart_cfg);",
                    f"    DL_UART_Main_setOversampling({inst}, DL_UART_OVERSAMPLING_RATE_16X);",
                    f"    DL_UART_Main_setBaudRateDivisor({inst}, {ibrd}U, {fbrd}U);",
                    f"    DL_UART_Main_enableInterrupt({inst},",
                    "        DL_UART_MAIN_INTERRUPT_BREAK_ERROR |",
                    "        DL_UART_MAIN_INTERRUPT_DMA_DONE_RX |",
                    "        DL_UART_MAIN_INTERRUPT_FRAMING_ERROR |",
                    "        DL_UART_MAIN_INTERRUPT_NOISE_ERROR |",
                    "        DL_UART_MAIN_INTERRUPT_OVERRUN_ERROR |",
                    "        DL_UART_MAIN_INTERRUPT_PARITY_ERROR |",
                    "        DL_UART_MAIN_INTERRUPT_RX_TIMEOUT_ERROR);",
                    f"    DL_UART_Main_enableDMAReceiveEvent({inst}, DL_UART_DMA_INTERRUPT_RX);",
                    f"    DL_UART_Main_enableDMATransmitEvent({inst});",
                    f"    DL_UART_Main_enableFIFOs({inst});",
                    f"    DL_UART_Main_setRXFIFOThreshold({inst}, DL_UART_RX_FIFO_LEVEL_ONE_ENTRY);",
                    f"    DL_UART_Main_setTXFIFOThreshold({inst}, DL_UART_TX_FIFO_LEVEL_ONE_ENTRY);",
                    f"    DL_UART_Main_setRXInterruptTimeout({inst}, 15U);",
                    f"    DL_UART_Main_enable({inst});",
                    "}",
                ]
            )
        )
        c_dma_inits += [
            "    {",
            "        static const DL_DMA_Config rx_cfg = {",
            "            .transferMode = DL_DMA_SINGLE_TRANSFER_MODE,",
            "            .extendedMode = DL_DMA_NORMAL_MODE,",
            "            .destIncrement = DL_DMA_ADDR_INCREMENT,",
            "            .srcIncrement = DL_DMA_ADDR_UNCHANGED,",
            "            .destWidth = DL_DMA_WIDTH_BYTE,",
            "            .srcWidth = DL_DMA_WIDTH_BYTE,",
            f"            .trigger = {rx_trig},",
            "            .triggerType = DL_DMA_TRIGGER_TYPE_EXTERNAL,",
            "        };",
            "        static const DL_DMA_Config tx_cfg = {",
            "            .transferMode = DL_DMA_SINGLE_TRANSFER_MODE,",
            "            .extendedMode = DL_DMA_NORMAL_MODE,",
            "            .destIncrement = DL_DMA_ADDR_UNCHANGED,",
            "            .srcIncrement = DL_DMA_ADDR_INCREMENT,",
            "            .destWidth = DL_DMA_WIDTH_BYTE,",
            "            .srcWidth = DL_DMA_WIDTH_BYTE,",
            f"            .trigger = {tx_trig},",
            "            .triggerType = DL_DMA_TRIGGER_TYPE_EXTERNAL,",
            "        };",
            f"        DL_DMA_initChannel(DMA, {rx_ch}U, (DL_DMA_Config *) &rx_cfg);",
            f"        DL_DMA_initChannel(DMA, {tx_ch}U, (DL_DMA_Config *) &tx_cfg);",
            "    }",
        ]

    # 4. 普通 GPIO 与 EXTI 配置
    gpio_macro_map = {
        "BOARD_LED": ("LED_GPIO_PORT", "LED_GPIO_BOARD_LED_PIN"),
        "LED3":      ("LED_GPIO_PORT", "LED_GPIO_LED3_PIN"),
        "LED4":      ("LED_GPIO_PORT", "LED_GPIO_LED4_PIN"),
        "BUZZER":    ("BUZZER_GPIO_PORT", "BUZZER_GPIO_BUZZER_PIN"),
        "KEY1":      ("KEY_GPIO_KEY1_PORT", "KEY_GPIO_KEY1_PIN"),
        "KEY2":      ("KEY_GPIO_KEY2_PORT", "KEY_GPIO_KEY2_PIN"),
        "KEY3":      ("KEY_GPIO_KEY3_PORT", "KEY_GPIO_KEY3_PIN"),
        "BOARD_KEY": ("BOARD_GPIO_BOARD_KEY_PORT", "BOARD_GPIO_BOARD_KEY_PIN"),
        "AIN1":      ("MOTOR_GPIO_AIN1_PORT", "MOTOR_GPIO_AIN1_PIN"),
        "AIN2":      ("MOTOR_GPIO_AIN2_PORT", "MOTOR_GPIO_AIN2_PIN"),
        "BIN1":      ("MOTOR_GPIO_BIN1_PORT", "MOTOR_GPIO_BIN1_PIN"),
        "BIN2":      ("MOTOR_GPIO_BIN2_PORT", "MOTOR_GPIO_BIN2_PIN"),
        "ENC_L_A":   ("ENCODER_GPIO_ENC_L_A_PORT", "ENCODER_GPIO_ENC_L_A_PIN"),
        "ENC_L_B":   ("ENCODER_GPIO_ENC_L_B_PORT", "ENCODER_GPIO_ENC_L_B_PIN"),
        "ENC_R_A":   ("ENCODER_GPIO_ENC_R_A_PORT", "ENCODER_GPIO_ENC_R_A_PIN"),
        "ENC_R_B":   ("ENCODER_GPIO_ENC_R_B_PORT", "ENCODER_GPIO_ENC_R_B_PIN"),
        "GRAY_AD0":  ("GRAY_SENSOR_GPIO_PORT", "GRAY_SENSOR_GPIO_AD0_PIN"),
        "GRAY_AD1":  ("GRAY_SENSOR_GPIO_PORT", "GRAY_SENSOR_GPIO_AD1_PIN"),
        "GRAY_AD2":  ("GRAY_SENSOR_GPIO_PORT", "GRAY_SENSOR_GPIO_AD2_PIN"),
        "GRAY_OUT":  ("GRAY_SENSOR_GPIO_PORT", "GRAY_SENSOR_GPIO_OUT_PIN"),
    }
    emitted_port_macros: Set[str] = set()
    exti_low: Dict[str, List[str]] = {}
    exti_high: Dict[str, List[str]] = {}
    exti_pins: Dict[str, List[str]] = {}

    for name, item in cfg.get("gpio", {}).items():
        pin = item["pin"].upper()
        mode = item.get("mode", "in").lower()
        claim_pin(used_pins, pin, f"GPIO:{name}")
        port, bit, pincm = parse_pin(pin, has_gpioc)

        if name in gpio_macro_map:
            port_macro, pin_macro = gpio_macro_map[name]
            if port_macro not in emitted_port_macros:
                h_lines.append(f"#define {port_macro} ({port})")
                emitted_port_macros.add(port_macro)
            h_lines.append(f"#define {pin_macro} (DL_GPIO_PIN_{bit})")
        else:
            h_lines += [
                f"#define BOARD_PIN_{name}_PORT ({port})",
                f"#define BOARD_PIN_{name}_PIN  (DL_GPIO_PIN_{bit})",
            ]

        if mode in ("out_low", "out_high"):
            c_gpio_init.append(f"    DL_GPIO_initDigitalOutput(IOMUX_PINCM{pincm});")
            if mode == "out_high":
                c_gpio_init.append(f"    DL_GPIO_setPins({port}, DL_GPIO_PIN_{bit});")
            else:
                c_gpio_init.append(f"    DL_GPIO_clearPins({port}, DL_GPIO_PIN_{bit});")
            c_gpio_init.append(f"    DL_GPIO_enableOutput({port}, DL_GPIO_PIN_{bit});")
        else:
            resistor = "DL_GPIO_RESISTOR_NONE"
            if "pu" in mode:
                resistor = "DL_GPIO_RESISTOR_PULL_UP"
            elif "pd" in mode:
                resistor = "DL_GPIO_RESISTOR_PULL_DOWN"
            c_gpio_init.append(
                f"    DL_GPIO_initDigitalInputFeatures(IOMUX_PINCM{pincm}, "
                f"DL_GPIO_INVERSION_DISABLE, {resistor}, "
                "DL_GPIO_HYSTERESIS_DISABLE, DL_GPIO_WAKEUP_DISABLE);"
            )
            if "exti" in mode:
                edge = "RISE_FALL"
                if "rise" in mode and "both" not in mode:
                    edge = "RISE"
                elif "fall" in mode and "both" not in mode:
                    edge = "FALL"
                pol = f"DL_GPIO_PIN_{bit}_EDGE_{edge}"
                if bit < 16:
                    exti_low.setdefault(port, []).append(pol)
                else:
                    exti_high.setdefault(port, []).append(pol)
                exti_pins.setdefault(port, []).append(f"DL_GPIO_PIN_{bit}")

    for port, pols in exti_low.items():
        c_gpio_init.append(f"    DL_GPIO_setLowerPinsPolarity({port}, {' | '.join(pols)});")
    for port, pols in exti_high.items():
        c_gpio_init.append(f"    DL_GPIO_setUpperPinsPolarity({port}, {' | '.join(pols)});")
    for port, pins in exti_pins.items():
        mask = " | ".join(pins)
        c_gpio_init += [
            f"    DL_GPIO_clearInterruptStatus({port}, {mask});",
            f"    DL_GPIO_enableInterrupt({port}, {mask});",
        ]

    h_lines += [
        "",
        "void SYSCFG_DL_init(void);",
        "",
        "#ifdef __cplusplus",
        "}",
        "#endif",
        "",
        "#endif",
        "",
    ]

    # 5. 时钟初始化（80 MHz SYSPLL 或 32 MHz 默认）
    if cpu_mhz == 80:
        sysctl_code = """static const DL_SYSCTL_SYSPLLConfig g_syspll_cfg = {
    .inputFreq   = DL_SYSCTL_SYSPLL_INPUT_FREQ_32_48_MHZ,
    .rDivClk2x   = 3,
    .rDivClk1    = 0,
    .rDivClk0    = 0,
    .enableCLK2x = DL_SYSCTL_SYSPLL_CLK2X_ENABLE,
    .enableCLK1  = DL_SYSCTL_SYSPLL_CLK1_DISABLE,
    .enableCLK0  = DL_SYSCTL_SYSPLL_CLK0_DISABLE,
    .sysPLLMCLK  = DL_SYSCTL_SYSPLL_MCLK_CLK2X,
    .sysPLLRef   = DL_SYSCTL_SYSPLL_REF_SYSOSC,
    .qDiv        = 4,
    .pDiv        = DL_SYSCTL_SYSPLL_PDIV_1,
};

static bool SysctlVerifyPll(void)
{
    DL_SYSCTL_setFCCPeriods(DL_SYSCTL_FCC_TRIG_CNT_01);
    DL_SYSCTL_configFCC(DL_SYSCTL_FCC_TRIG_TYPE_RISE_RISE,
        DL_SYSCTL_FCC_TRIG_SOURCE_LFCLK, DL_SYSCTL_FCC_CLOCK_SOURCE_SYSPLLCLK2X);
    uint32_t timeout = 0U;
    DL_SYSCTL_startFCC();
    while ((DL_SYSCTL_isFCCDone() == 0U) && (timeout++ < 65U)) {
        delay_cycles(977U);
    }
    uint32_t pll_cnt = DL_SYSCTL_readFCC();

    DL_SYSCTL_configFCC(DL_SYSCTL_FCC_TRIG_TYPE_RISE_RISE,
        DL_SYSCTL_FCC_TRIG_SOURCE_LFCLK, DL_SYSCTL_FCC_CLOCK_SOURCE_SYSOSC);
    timeout = 0U;
    DL_SYSCTL_startFCC();
    while ((DL_SYSCTL_isFCCDone() == 0U) && (timeout++ < 65U)) {
        delay_cycles(977U);
    }
    uint32_t osc_cnt = DL_SYSCTL_readFCC();
    if (osc_cnt == 0U) {
        return false;
    }
    uint32_t ratio = (pll_cnt * FLOAT_TO_INT_SCALE) / osc_cnt;
    return (ratio > FCC_LOWER_BOUND) && (ratio < FCC_UPPER_BOUND);
}

static void SYSCFG_DL_SYSCTL_init(void)
{
    DL_SYSCTL_setBORThreshold(DL_SYSCTL_BOR_THRESHOLD_LEVEL_0);
    DL_SYSCTL_setFlashWaitState(DL_SYSCTL_FLASH_WAIT_STATE_2);
    DL_SYSCTL_setSYSOSCFreq(DL_SYSCTL_SYSOSC_FREQ_BASE);
    DL_SYSCTL_configSYSPLL((DL_SYSCTL_SYSPLLConfig *) &g_syspll_cfg);

    /* 有界重试防锁死：若 PLL 异常无法锁定，回落 32 MHz SYSOSC 保证 SWD 随时可连。 */
    bool pll_locked = false;
    for (uint8_t attempt = 0U; attempt < 8U; ++attempt) {
        if (SysctlVerifyPll()) {
            pll_locked = true;
            break;
        }
        DL_SYSCTL_disableSYSPLL();
        DL_SYSCTL_enableSYSPLL();
        uint32_t wait = 0U;
        while (((DL_SYSCTL_getClockStatus() & SYSCTL_CLKSTATUS_SYSPLLGOOD_MASK) !=
                DL_SYSCTL_CLK_STATUS_SYSPLL_GOOD) && (wait++ < 100000U)) {
        }
    }
    if (!pll_locked) {
        DL_SYSCTL_disableSYSPLL();
        return;
    }

    DL_SYSCTL_setULPCLKDivider(DL_SYSCTL_ULPCLK_DIV_2);
    DL_SYSCTL_setMCLKSource(SYSOSC, HSCLK, DL_SYSCTL_HSCLK_SOURCE_SYSPLL);
    const uint32_t ready_mask = DL_SYSCTL_CLK_STATUS_SYSPLL_GOOD |
                                DL_SYSCTL_CLK_STATUS_HSCLK_GOOD |
                                DL_SYSCTL_CLK_STATUS_LFOSC_GOOD;
    uint32_t clk_wait = 0U;
    while (((DL_SYSCTL_getClockStatus() & ready_mask) != ready_mask) &&
           (clk_wait++ < 100000U)) {
    }
}"""
    else:
        sysctl_code = """static void SYSCFG_DL_SYSCTL_init(void)
{
    DL_SYSCTL_setBORThreshold(DL_SYSCTL_BOR_THRESHOLD_LEVEL_0);
    DL_SYSCTL_setSYSOSCFreq(DL_SYSCTL_SYSOSC_FREQ_BASE);
}"""

    c_lines: List[str] = [
        "/* 由 tools/board_gen.py 根据 board.json 自动生成，请勿手工修改。 */",
        '#include "ti_msp_dl_config.h"',
        "",
        "static void SYSCFG_DL_initPower(void)",
        "{",
        *c_power_reset,
        *c_power_en,
        "    delay_cycles(POWER_STARTUP_DELAY);",
        "}",
        "",
        "static void SYSCFG_DL_GPIO_init(void)",
        "{",
        *c_gpio_init,
        "}",
        "",
        sysctl_code,
        "",
        *c_periph_inits,
        "",
        "static void SYSCFG_DL_DMA_init(void)",
        "{",
        *c_dma_inits,
        "}",
        "",
        "SYSCONFIG_WEAK void SYSCFG_DL_init(void)",
        "{",
        "    SYSCFG_DL_initPower();",
        "    SYSCFG_DL_GPIO_init();",
        "    SYSCFG_DL_SYSCTL_init();",
        *c_init_calls,
        "    SYSCFG_DL_DMA_init();",
        "}",
        "",
    ]

    out_dir.mkdir(parents=True, exist_ok=True)
    h_text = "\n".join(h_lines)
    c_text = "\n".join(c_lines)
    h_path = out_dir / "ti_msp_dl_config.h"
    c_path = out_dir / "ti_msp_dl_config.c"
    changed = False
    if not h_path.exists() or h_path.read_text(encoding="utf-8") != h_text:
        h_path.write_text(h_text, encoding="utf-8")
        changed = True
    if not c_path.exists() or c_path.read_text(encoding="utf-8") != c_text:
        c_path.write_text(c_text, encoding="utf-8")
        changed = True
    status = "Generated" if changed else "Up-to-date"
    print(f"[board_gen] {status} {mcu} ({cpu_mhz} MHz) config -> {out_dir}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate MSPM0 DriverLib config from JSON")
    parser.add_argument("--board", required=True, type=Path, help="Path to board.json")
    parser.add_argument("--sdk", required=True, type=Path, help="Path to MSPM0 SDK root")
    parser.add_argument("--out", required=True, type=Path, help="Output directory")
    parser.add_argument("--mcu", default=None, help="Optional MCU override")
    args = parser.parse_args()
    generate(args.board, args.sdk, args.out, args.mcu)


if __name__ == "__main__":
    main()
