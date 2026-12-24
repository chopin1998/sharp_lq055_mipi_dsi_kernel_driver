# 60 块包邮的夏普屏，接上 300 块捡漏的 RK3576

**Sharp LQ055 × MYIR MYD-LR3576**　/　1920 × 1080　/　60 Hz　/　Debian + LXQt / Wayland

<p align="center">
  <img src="docs/sharp-front.png" width="48%" alt="Sharp 横屏与 RK3576 开发板的左前方装配渲染图">
  <img src="docs/sharp-rear.png" width="48%" alt="后侧视角的弧形屏框、双支臂、转接板和排线护罩">
</p>

屏幕 60 块，还包邮。RK3576 开发板 300 块捡的。两件大头加起来 **360 块**，转接板、排线和支架另算。

买回来往桌上一摆，屏幕拖着一条 39 针的软排线，板上留了个 30 针的 J5。中间差的这一小段，最后画了一块 PCB，写了个 Linux 驱动，顺手把屏幕也立了起来。

[看原理图](hardware/sharp_lq055t3sx02z/sharp_lq055t3sx02z.pdf) · [打开 KiCad 工程](hardware/sharp_lq055t3sx02z/sharp_lq055t3sx02z.kicad_pro) · [下载 FreeCAD 支架](mechanical/Sharp-Split-18.FCStd?raw=true) · [读面板驱动](panel-sharp-lq055.c)

## 从 J5 到屏幕

```text
RK3576 ── J5 ── 30P FFC ── J1 [ 转接板 ] J2 ── 39P FPC ── Sharp LQ055
                              │
                              ├── TPS65132W  正负偏压
                              └── 双路 LED 背光
```

图像走四条 MIPI DSI 数据通道，RGB888。屏幕天生是竖的，原生 1080 × 1920，实机跑到 60.05 Hz。装到板子上横着用，在 Labwc 里向左转 90°，正好一块 1080p 小桌面。

开机时，驱动先读 I²C4 上的偏置芯片，再趁视频流还没开始，问屏幕要一次电源状态。这是实机启动日志里的两行。

```text
DCS power ret=1 mode=0x98
bias and panel verified, backlight 11
```

两边都应答、状态符合预期，驱动才会在显示开启序列完成后点亮背光。初始亮度是 11/255，内核报告的 PWM 占空比约 9.8%。拔屏场景还没实测。

**第一次接屏前**，先看[转接板说明](hardware/sharp_lq055t3sx02z/README.md)，核对排线触点方向和正负偏压。TPS65132W 需要预先配置，驱动只读寄存器。焊板时可以下载[交互式 BOM](hardware/sharp_lq055t3sx02z/bom/ibom.html) 在浏览器里打开。

## 一根 50 mm 排线决定了支架的样子

想把屏往板子里收一点，又得给 J5 边上那根白排线留个弯。最后选了 **105° 倾角、屏下沿内移 18 mm** 的版本。两条支臂直接固定在开发板上，排线外侧有个能单拆的弧形护罩，换线时不用把屏揭下来。

[Sharp-Split-18.FCStd](mechanical/Sharp-Split-18.FCStd) 里，打开 `00 尺寸与试装调节` 就能改尺寸。要打印的零件是屏框、左臂、右臂和排线罩，编号从 `01` 到 `03B`。开发板、转接板和紧固件都放在同一个装配里，方便对位置。支架已做模型检查，排线弯曲余量和热熔铜柱松紧还待实物试装。

## 编译驱动

实机用的是 MYIR 的 `6.12.69-myir-gk-dyn1 #5` 内核，面板按 Sharp LQ055T3SX02Z 的时序驱动，设备树兼容串为 `sharp,lq055t3sx02z`。

| 文件 | 用途 |
| --- | --- |
| [panel-sharp-lq055.c](panel-sharp-lq055.c) | 上下电时序、DSI 初始化、屏幕握手和背光控制 |
| [board/sharp.dtsi](board/sharp.dtsi) | 在 `myd-lr3576j-gk.dts` 末尾引入，配置 DSI、PWM、GPIO 和 VP0 时钟 |
| [board/rk3576.patch](board/rk3576.patch) | 调整 RK3576 DSI 主机停流顺序，实机的 #5 内核已包含此补丁 |
| [verified/panel-sharp-lq055.ko](verified/panel-sharp-lq055.ko) | 在上述内核上重启验证过的模块 |

准备好对应内核的源码、构建输出和 ARM64 交叉工具链，在仓库根目录运行以下命令。

```sh
sha256sum -c SHA256SUMS
./build.sh
```

脚本默认从 `~/Build/rk3576_kernel` 取 SDK。目录结构相同时用 `K` 指定 SDK 根目录，也可以分别设置 `KERNEL_SRC`、`KERNEL_OUT` 和 `CROSS_COMPILE`。脚本只编译外部模块，生成 `build/panel-sharp-lq055.ko`。内核补丁和设备树需要在 BSP 里单独构建。

## SSH 开关屏和调亮度

在开发板的仓库根目录安装或更新 [screenctl](scripts/screenctl)：

```sh
sudo install -m 755 scripts/screenctl /usr/local/bin/screenctl
```

用登录桌面的同一个用户连上 SSH，就能直接控制屏幕。

```sh
screenctl brightness 9    # 调到 9 档
screenctl brightness      # 输出 9，方便脚本读取
screenctl off             # 记住当前档位，关 DSI、面板供电和背光
screenctl on              # 恢复 1920×1080 横屏和 9 档亮度
screenctl status          # 查看面板、电源和 PWM 状态
```

也可以在电脑上一条命令调亮度：

```sh
ssh marco@myd-lr3576-debian.local screenctl brightness 11
```

亮屏时可设 **0–255**。设成 0 会保留视频输出，背光熄灭。若关屏前设的是 0，唤醒后也会恢复到 0，用 `screenctl brightness 11` 就能点亮。

### 重启后恢复亮度

`screenctl -b 100` 和 `screenctl brightness 100` 一样，调完就把数值写进 **`~/.local/state/sharp-screen/brightness`**。文件里只有一行数字。直接写 `/sys` 不会更新这个文件，但执行 `screenctl off` 时会再读一次实际亮度并保存。关屏后可以查亮度，要调亮度先运行 `screenctl on`。

驱动上电时先点到 11 档。桌面启动后运行 `screenctl restore`，等面板就绪再恢复上次的亮度。第一次用还没有记录时，脚本会保留当前亮度。**如果保存的是 0，登录后背光也会熄灭**，可以通过 SSH 执行 `screenctl -b 100` 重新点亮。

这块板用 LXQt + Labwc 自动登录。把下面三行放进 `~/.config/labwc-lxqt/autostart`，排在 `wlr-randr` 设置横屏之后、`exec lxqt-session` 之前。已有的行不用重复加。

```sh
echo tty10 > "$XDG_RUNTIME_DIR/sharp-labwc-vt"
echo "$WAYLAND_DISPLAY" > "$XDG_RUNTIME_DIR/sharp-labwc-display"
/usr/local/bin/screenctl restore
```

前两行让 SSH 下的 `screenctl on/off` 找到 Labwc 会话，开关屏需要安装 `wlopm`。这里用的是 `tty10`，其他机器可在桌面终端用 `cat /sys/class/tty/tty0/active` 核对。只想恢复亮度，加最后一行就够了。

X11 下把 `/usr/local/bin/screenctl restore` 加到桌面自启动项即可。开关屏走 `xrandr`，按 `:0` 和单屏 `DSI-1` 配置，唤醒时向左旋转 90°。

桌面用户需要能通过 `sudo -n` 用 `cat` 读取 `/sys/kernel/debug/pwm`、用 `tee` 写入 `/sys/class/backlight/backlight/brightness`。可先在 SSH 里运行 `screenctl restore`，再用 `screenctl status` 核对亮度和 PWM。

## 用 /sys 调亮度

屏幕亮着时，在板上执行下面的命令。直接写 sysfs 也能调亮度。

```sh
bl=/sys/class/backlight/backlight
cat "$bl/max_brightness"      # 最大值
cat "$bl/brightness"          # 当前设定值
echo 9  | sudo tee "$bl/brightness"  # 调暗一点
echo 11 | sudo tee "$bl/brightness"  # 恢复默认亮度
```

亮度档位通过设备树查表映射到 PWM。实机从 11 调到 9，高电平时间从 4901 ns 降到 4705 ns，周期都是 50000 ns。

写入 `0` 只熄灭背光，面板仍在接收画面。要连面板一起关，用 `screenctl off`。关屏后 `brightness` 可能仍显示 11，这是保留的设定值。此时看 `screenctl status`，实际关屏时会看到：

```text
off | DSI-1 disabled | bl_power=4 | PWM duty=0ns | brightness setting=11/255
```

## 板上调试

偏置芯片地址为 `0x3e`，寄存器 `00 / 01 / 03` 的预期值依次为 `12 / 10 / 43`（十六进制）。退出休眠后，驱动最多读三次 DCS `0x0A`，接受 `0x98` 或 `0x9c`。关闭面板前先关背光。空板调试时可用模块参数 `bench=1` 禁止自动点灯。

```sh
sudo dmesg | grep panel-sharp
cat /sys/class/backlight/backlight/{brightness,bl_power}
sudo cat /sys/kernel/debug/pwm
```

---

面板驱动采用 GPL-2.0-only。FreeCAD 支架源文件已公开，支架许可待定。

## 板子上的另一个小改动

[让 ADB 跟着 JP1 自动启停](board/jp1-adb/)。上面的 USB 口切到 Host，米尔自带的 adbd 还在反复重试，内核日志每秒刷一遍。加两份配置就能解决，和屏幕驱动分开安装。
