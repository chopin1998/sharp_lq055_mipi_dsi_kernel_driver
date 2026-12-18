# Sharp LQ055T3SX02Z MIPI DSI 面板驱动

适用于 MYIR MYD-LR3576J-GK J5 转接板。已验证的系统为 6.12.69-myir-gk-dyn1 #5，四通道 RGB888，1080×1920，约 60.05 Hz。设备树兼容串为 `sharp,lq055t3sx02z`。

## 构建

在项目目录运行以下命令。默认使用本机已编译的 `~/Build/rk3576_kernel`，可用 K 指定其他 SDK 根目录，或分别指定 KERNEL_SRC、KERNEL_OUT、CROSS_COMPILE。

```sh
sha256sum -c SHA256SUMS
./build.sh
```

新模块输出到 `build/panel-sharp-lq055.ko`。原板重启验证过的文件保存在 `verified/panel-sharp-lq055.ko`。构建路径会影响调试信息。板上模块位于 `/lib/modules/6.12.69-myir-gk-dyn1/extra/panel-sharp-lq055.ko`，旧版备份在 `/root/sharp-rev2-backup.ko`。

## 板级依赖

- `board/sharp.dtsi` 在 MYIR 的 myd-lr3576j-gk.dts 末尾包含，配置 DSI、PWM、电源 GPIO 和 VP0 时钟。
- `board/rk3576.patch` 是 #5 内核已应用的 DSI 主机停流顺序补丁。构建脚本只编译外部面板模块。
- 转接板 TPS65132W 的 EEPROM 需预先配置。驱动只读 I²C4 地址 0x3e 的寄存器 00、01、03，依次要求 12、10、43（十六进制）。

## 背光与验证

退出休眠后、视频启动前读取 DCS 0x0A，最多三次，接受 0x98 或 0x9c。偏置配置和面板应答均通过，且显示开启序列发送成功后，背光设为 11/255。禁用面板时先关背光。模块参数 bench=1 禁止自动开灯。

本板重启读到 0x98，PWM 周期 50000 ns，占空时间 4901 ns。未做拔屏测试。面板原生分辨率为 1080×1920，开发板的 XFCE 显示配置为 DSI-1 向左旋转 90°，桌面尺寸为 1920×1080。可在板端检查以下项目。

```sh
sudo dmesg | grep panel-sharp
cat /sys/class/backlight/backlight/{brightness,bl_power}
sudo cat /sys/kernel/debug/pwm
```

## J5 转接板

[KiCad 工程](hardware/sharp_lq055t3sx02z/sharp_lq055t3sx02z.kicad_pro) · [原理图 PDF](hardware/sharp_lq055t3sx02z/sharp_lq055t3sx02z.pdf) · [转接板说明](hardware/sharp_lq055t3sx02z/README.md) · [交互式 BOM](hardware/sharp_lq055t3sx02z/bom/ibom.html)

仓库内的 hardware 目录保存提交时的设计快照。开发机上的 adapter-local 链接指向同级 kicad_proj 下的原工程。原工程修改后可在仓库根目录执行以下命令更新快照，再通过 git diff 核对改动。原工程删除的文件需要单独核对。

```sh
rsync -a --exclude=.history --exclude='*.kicad_prl' --exclude='*.lck' --exclude='*-backups/' adapter-local/ hardware/sharp_lq055t3sx02z/
```
