"""0x2B 协议目录。数值与协议同单位；频率以 mHz 保存。

CONFIG_FIELDS 与 DIAGNOSTICS 不重叠，合计 184 个可读索引。
None 表示协议未指定固定值，必须读取当前配置/设备能力，不能当成 0。
"""
from __future__ import annotations

PROTOCOL_VERSION = 0x2B
VALUE_TYPES = {0: "uint32", 1: "float32", 2: "float32 × 2", 3: "uint32 × 2"}


def _config(key, name, unit, value_type, default0, min0, max0, group, help,
            default1=0, min1=0, max1=0):
    return dict(key=key, name=name, unit=unit, value_type=value_type,
                default0=default0, default1=default1, min0=min0, max0=max0,
                min1=min1, max1=max1, writable=True, group=group, help=help)


CONFIG_FIELDS = [
    _config(0x0001, "IMU 上报频率", "mHz", 0, 200000, 1, 800000, "传感器",
            "改变 CAN 上报频率；不改变 IMU 的底层采样率。"),
    _config(0x0002, "六维力上报频率", "mHz", 0, 200000, 1, 800000, "传感器",
            "改变 CAN 上报频率；不改变六维力的底层采样率。"),
    _config(0x0003, "手指 1 触觉上报频率", "mHz", 0, 83300, 1, 83300, "传感器",
            "每组 8 帧，包含本指 3025、2015 点阵及合力。"),
    _config(0x0004, "手指 2 触觉上报频率", "mHz", 0, 83300, 1, 83300, "传感器",
            "每组 8 帧，包含本指 3025、2015 点阵及合力。"),
    _config(0x0005, "传感器输出使能", "位掩码", 0, 0x0F, 0, 0x0F, "传感器",
            "bit0 IMU；bit1 六维力；bit2 手指 1；bit3 手指 2。0 全关，15 全开。"),
    _config(0x0006, "电机控制频率", "mHz", 0, 200000, 1000, 500000, "电机",
            "上限 min(500000, 0x0041)，且不得低于当前反馈频率；成对调整优先用 0x0008。"),
    _config(0x0007, "电机反馈频率", "mHz", 0, 200000, 1000, 500000, "电机",
            "上限 min(500000, 0x0046, 当前控制频率)。"),
    _config(0x0008, "电机控制 / 反馈频率", "mHz", 3, 200000, 1000, 500000, "电机",
            "value0 控制，value1 反馈；反馈≤控制；分别不超过 0x0041、0x0046；两值原子提交。",
            default1=200000, min1=1000, max1=500000),
    _config(0x0010, "待生效节点号", "节点", 0, 1, 1, 31, "设备",
            "写入后需保存并重启生效；同一 CAN 总线节点号不得重复。"),
    _config(0x0020, "位置软限位范围", "rad", 2, None, None, None, "电机",
            "value0 下限，value1 上限；有限数且下限＜上限；整体包含于当前 0x0042 逻辑位置范围。",
            default1=None, min1=None, max1=None),
    _config(0x0021, "位置软限位使能", "开关", 0, 0, 0, 1, "电机",
            "0 关闭，1 开启；开启时运动目标受 0x0020 限制。"),
    _config(0x0022, "最大运动速度", "rad/s", 1, None, 0, None, "电机",
            "有限正数，必须严格大于 0，且不得超过 0x0043.value0；默认值来自产品配置。"),
]

INPUT_SOURCES = (
    "IMU", "六维力", "手指 1 · 3025 点阵", "手指 1 · 3025 合力",
    "手指 1 · 2015 点阵", "手指 1 · 2015 合力", "手指 2 · 3025 点阵",
    "手指 2 · 3025 合力", "手指 2 · 2015 点阵", "手指 2 · 2015 合力",
)
OUTPUT_SOURCES = ("IMU", "六维力", "手指 1 触觉整组", "手指 2 触觉整组")
TASKS = ("COMM", "SENSOR", "HEALTH")


def _diag(key, name, unit="次", value_type=0, group="诊断", help=""):
    return dict(key=key, name=name, unit=unit, value_type=value_type, group=group,
                help=help, writable=False)


DIAGNOSTICS = [
    _diag(0x0030, "配置状态", "位掩码", group="设备",
          help="bit0 DIRTY 未保存；bit1 NODE_PENDING 节点待重启；bit2 SN_PENDING 序列号待重启。"),
    _diag(0x0031, "动作编号高水位", "编号", group="设备",
          help="当前 boot 中 ACTION 与 WRITE_AND_SAVE 共用的最大已受理 action_id。"),
    _diag(0x0040, "控制能力", "位掩码", group="能力", help="bit0 位置控制；bit1 阻抗控制；bit2 用户设零。"),
    _diag(0x0041, "最高控制频率", "mHz", group="能力", help="设备报告的控制上限，协议范围 200000～500000 mHz。"),
    _diag(0x0042, "逻辑位置范围", "rad", 2, "能力", "当前用户零位下的机械行程：value0 下限，value1 上限。"),
    _diag(0x0043, "运动能力上限", "rad/s · rad/s²", 2, "能力", "value0 最高速度，value1 最高加/减速度。"),
    _diag(0x0044, "输出转矩上限", "N·m", 1, "能力", "阻抗控制总输出的绝对值上限。"),
    _diag(0x0045, "阻抗增益上限", "N·m/rad · N·m·s/rad", 2, "能力", "value0 最大 Kp，value1 最大 Kd。"),
    _diag(0x0046, "最高反馈频率", "mHz", group="能力", help="设备报告的状态上报上限，协议范围 200000～500000 mHz。"),
    _diag(0x0047, "反馈新鲜度门限", "μs", group="能力", help="正整数；数据年龄超过该值判为 STALE。"),
    _diag(0x0048, "物理量支持掩码", "位掩码", group="能力", help="bit0..7 对应电机反馈物理量；不支持项不可作为有效测量。"),
]

_INPUT_METRICS = (
    (0x100, "有效输入数", "次", "累计有效输入数；正常最新值覆盖不算丢失。"),
    (0x110, "输入错误通知数", "次", "同轮错误可能合并。"),
    (0x1D0, "CRC 错误数", "次", "可归属本输入源的 CRC 错误。"),
    (0x1E0, "格式错误数", "次", "可归属本输入源的格式错误。"),
    (0x1F0, "输入 FIFO 溢出数", "次", "输入 FIFO 溢出次数。"),
    (0x200, "启动状态", "位字段", "bit0..7 阶段；bit8..15 重试数；bit16..31 错误码。"),
    (0x210, "实际输入频率", "mHz", "最近观察窗口的源输入频率，不是 CAN 上报频率。"),
    (0x220, "数量未知的输入丢失", "次", "数量无法确定的输入丢失事件数。"),
)
for _base, _metric, _unit, _help in _INPUT_METRICS:
    DIAGNOSTICS.extend(_diag(_base + i, f"{name} · {_metric}", _unit,
                            group="源输入", help=_help) for i, name in enumerate(INPUT_SOURCES))

_OUTPUT_METRICS = (
    (0x120, "READY 记录替换数", "次", "READY 记录被新记录替换的次数。"),
    (0x130, "输出记录丢弃数", "次", "输出记录丢弃总数。"),
    (0x140, "错过报告周期数", "次", "错过的计划报告周期数。"),
    (0x150, "已生成报告数", "次", "含无有效样本的诊断报告；触觉以完整组为单位。"),
    (0x160, "REPEATED 报告数", "次", "根据公共 flags 的 REPEATED 位统计。"),
    (0x170, "STALE 报告数", "次", "根据公共 flags 的 STALE 位统计。"),
    (0x180, "输出拒绝数", "次", "被拒绝的输出记录数。"),
    (0x190, "输出过期数", "次", "过期的输出记录数。"),
    (0x1A0, "ACTIVE 最大驻留", "μs", "单份 ACTIVE 输出记录的最大驻留时间。"),
    (0x1B0, "报告任务最大延迟", "μs", "报告任务相对计划时间的最大延迟。"),
    (0x1C0, "READY 槽高水位", "条", "最大值为 1。"),
)
for _base, _metric, _unit, _help in _OUTPUT_METRICS:
    DIAGNOSTICS.extend(_diag(_base + i, f"{name} · {_metric}", _unit,
                            group="报告输出", help=_help) for i, name in enumerate(OUTPUT_SOURCES))

for _key, _name, _unit, _help in (
    (0x230, "CAN0 TX 提交 BUSY", "次", "硬件发送提交返回忙的次数。"),
    (0x240, "CAN0 TX 接受", "帧", "被硬件接受的帧数。"),
    (0x250, "CAN0 TX 硬件完成", "帧", "实际硬件发送完成的帧数。"),
    (0x260, "CAN0 TX 失败", "次", "含达到期限后取消的发送。"),
    (0x270, "CAN0 软件 RX 高水位", "帧", "软件接收队列历史高水位。"),
    (0x280, "CAN0 RX 溢出通知", "次", "接收溢出通知次数。"),
    (0x290, "CAN0 bus-off", "次", "客户 CAN 接口 bus-off 次数。"),
):
    DIAGNOSTICS.append(_diag(_key, _name, _unit, group="CAN 总线", help=_help))

DIAGNOSTICS.extend([
    _diag(0x2A0, "手指 1 触觉整组丢弃", "组", group="报告输出", help="含待发替换和在发丢弃。"),
    _diag(0x2A1, "手指 2 触觉整组丢弃", "组", group="报告输出", help="含待发替换和在发丢弃。"),
    _diag(0x300, "任务故障锁存", "位掩码", group="RTOS", help="bit0 COMM；bit1 SENSOR。"),
    _diag(0x301, "获得喂看门狗资格次数", "次", group="RTOS", help="协议定义的诊断项；当前固件未启用看门狗时可为 0。"),
])

for _key, _name, _unit, _help in (
    (0x310, "管理应答 FIFO 高水位", "条", "管理应答队列历史高水位。"),
    (0x311, "最新目标槽高水位", "条", "最大值为 1。"),
    (0x312, "待上报状态槽高水位", "条", "最大值为 1。"),
    (0x313, "错误 FIFO 高水位", "条", "错误诊断队列历史高水位。"),
    (0x314, "新目标覆盖旧目标", "次", "新目标覆盖尚未提交的旧目标次数。"),
    (0x315, "待上报状态覆盖", "次", "未上报状态被更新状态覆盖的次数。"),
    (0x316, "错误诊断溢出", "次", "错误诊断队列溢出次数。"),
    (0x317, "命令超时停止", "次", "控制命令超时导致停止的次数。"),
    (0x318, "接受的新有效目标", "次", "同序号、同内容重复目标不计入。"),
    (0x319, "电机状态最大年龄", "μs", "电机状态数据的最大数据年龄。"),
    (0x31A, "目标提交最大延迟", "μs", "内部目标提交相对计划周期边界的最大延迟。"),
    (0x31B, "电机拒绝数", "次", "电机拒绝操作的次数。"),
    (0x31C, "电机状态超时", "次", "电机状态反馈超时次数。"),
    (0x31D, "舍弃过期逻辑轴状态", "次", "已过期的逻辑轴状态样本丢弃数。"),
    (0x31E, "有效电机状态样本", "次", "有效状态输入数，不等同于 CAN0 反馈输出数。"),
    (0x320, "逻辑轴状态位", "位掩码", "bit0 停稳；bit1 驱动使能；bit2 位置参考有效；bit3 反馈新鲜；bit4 故障；bit5 禁止控制。"),
    (0x321, "逻辑轴故障位", "位掩码", "统一 axis_fault_mask，按协议 7.2.2 解码。"),
):
    DIAGNOSTICS.append(_diag(_key, _name, _unit, group="电机与队列", help=_help))

for _i, _task in enumerate(TASKS):
    DIAGNOSTICS.append(_diag(0x350 + _i, f"{_task} 栈最小剩余", "word", group="RTOS", help="历史最小剩余栈；每 word 为 32 位。"))
    DIAGNOSTICS.append(_diag(0x360 + _i, f"{_task} CPU 占比", "‰", group="RTOS", help="最近统计窗口，0～1000；统计有效标志见 0x371。"))
DIAGNOSTICS.extend([
    _diag(0x370, "IDLE CPU 占比", "‰", group="RTOS", help="最近窗口空闲占比，0～1000。"),
    _diag(0x371, "CPU 统计有效", "开关", group="RTOS", help="统计结果是否有效。"),
    _diag(0x372, "CPU 统计窗口序号", "编号", group="RTOS", help="用于区分统计结果所属窗口。"),
])
DIAGNOSTICS.sort(key=lambda field: field["key"])
CONFIG_BY_KEY = {field["key"]: field for field in CONFIG_FIELDS}
READABLE_BY_KEY = {field["key"]: field for field in CONFIG_FIELDS + DIAGNOSTICS}

CAN_MESSAGES = [
    dict(base=base, name=name, direction=direction, length=length, purpose=purpose)
    for base, name, direction, length, purpose in (
        (0x000, "STOP_CMD", "主机→夹爪", 16, "停止；支持节点单播及 ID 0x000 广播"),
        (0x020, "EVENT", "夹爪→主机", 32, "故障、停止、任务和逻辑轴事件"),
        (0x100, "MOTOR_POSITION_CMD", "主机→夹爪", 48, "位置目标及速度、加减速度限制"),
        (0x120, "MOTOR_IMPEDANCE_CMD", "主机→夹爪", 48, "位置、速度、Kp、Kd、前馈力矩目标"),
        (0x160, "HEARTBEAT", "夹爪→主机", 20, "10 Hz 整机心跳、启动、就绪、故障及控制状态"),
        (0x180, "MOTOR_STATE", "夹爪→主机", 64, "电机状态、物理量、指令提交与接收信息"),
        (0x200, "FT_DATA", "夹爪→主机", 48, "六维力数据及源序号、有效信息"),
        (0x240, "IMU_DATA", "夹爪→主机", 48, "加速度、角速度、温度及源信息"),
        (0x400, "IDENTITY_REQ", "主机→夹爪", 8, "查询当前身份"),
        (0x420, "IDENTITY_RSP", "夹爪→主机", 64, "身份、型号、SN、节点、boot_id 等"),
        (0x440, "CAPS_REQ", "主机→夹爪", 8, "查询逻辑轴能力"),
        (0x460, "CAPS_RSP", "夹爪→主机", 64, "机械行程、频率及控制物理量能力"),
        (0x480, "TIME_REQ", "主机→夹爪", 16, "携带主机 t1 的对时请求"),
        (0x4A0, "TIME_RSP", "夹爪→主机", 32, "回显 t1，并返回设备接收 t2、回复 t3"),
        (0x600, "CONFIG_REQ", "主机→夹爪", 32, "184 索引读取；12 键 RAM 写入或写入并保存"),
        (0x620, "CONFIG_RSP", "夹爪→主机", 32, "配置数值、版本及操作状态"),
        (0x640, "SN_REQ", "主机→夹爪", 32, "读取待生效 SN 或写入新 SN"),
        (0x660, "SN_RSP", "夹爪→主机", 32, "SN、版本和状态；保存重启后身份 SN 生效"),
        (0x680, "ACTION_REQ", "主机→夹爪", 32, "设零、清零、清故障、保存、默认、重启"),
        (0x6A0, "ACTION_RSP", "夹爪→主机", 32, "维护动作结果及共享动作编号"),
        (0x700, "TACT1_DATA", "夹爪→主机", 64, "手指 1，每组 8×64 B；四路源及 129 点三轴数据"),
        (0x720, "TACT2_DATA", "夹爪→主机", 64, "手指 2，每组 8×64 B；四路源及 129 点三轴数据"),
    )
]

ACTIONS = {
    1: dict(name="设置电机用户零位", description="以当前位置设置用户零位；设零后重新读取逻辑位置范围及配置。"),
    2: dict(name="六维力清零", description="对六维力设置零点偏置。"),
    3: dict(name="清故障 / 恢复控制", description="清除可恢复故障并恢复控制接收；返回剩余故障位。"),
    4: dict(name="保存全部配置", description="保存全部待保存配置，包含待生效节点及 SN；不重启。"),
    5: dict(name="恢复默认配置", description="恢复产品默认配置；读取返回值及 DIRTY 状态，并按需要保存。"),
    6: dict(name="重启设备", description="设备回复后约 100 ms 重启；已保存的节点及 SN 随重启生效。"),
}

STATUS_NAMES = (
    "成功", "帧长错误", "协议版本不匹配", "状态条件未满足", "启动标识不匹配",
    "序号过旧或同号内容不同", "控制命令超时", "队列已满", "参数或配置版本错误",
    "数据源未就绪", "执行结果未知", "总线故障", "正在处理", "修改操作忙",
    "保存失败", "设备拒绝", "不支持",
)
FLAG_NAMES = {0: "数据有效", 1: "数据陈旧 / 无样本", 2: "数据饱和", 3: "数据源故障",
              4: "丢失 / 输出舍弃", 5: "软件估计时间", 6: "重复源样本"}
BOOT_STAGES = ("等待供电", "总线初始化", "探测", "配置", "验证输入", "就绪", "失败", "未验证")


def status_name(code):
    return STATUS_NAMES[code] if isinstance(code, int) and 0 <= code < len(STATUS_NAMES) else f"未知状态 {code}"


def flags_text(flags):
    values = [name for bit, name in FLAG_NAMES.items() if flags & (1 << bit)]
    if flags & 0x80:
        values.append("保留位非零")
    return "、".join(values) if values else "无标志"


def startup_text(value):
    stage, retries, error = value & 0xFF, (value >> 8) & 0xFF, (value >> 16) & 0xFFFF
    name = BOOT_STAGES[stage] if stage < len(BOOT_STAGES) else f"阶段 {stage}"
    return f"{name}；重试 {retries}；错误 0x{error:04X}"
