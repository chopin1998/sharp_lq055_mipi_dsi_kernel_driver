# 上面的 USB 口，跟着 JP1 走

米尔 MYD-LR3576 的两个 USB 3.0 口里，JP1 只管上面那个。下面的口一直可以接键鼠。

| JP1 | 上口 | 米尔 Debian 的 usbdevice.service |
| --- | --- | --- |
| 1–2 | Device，接电脑调试 | 自动启动 adbd |
| 2–3 | Host，接 U 盘等外设 | 自动停止 adbd |

内核负责切换角色。进入 Device 模式后，内核注册 `23000000.usb`，udev 通知 systemd 等 600 ms 再启动服务。切回 Host 时这个控制器从 UDC 列表消失，systemd 随即停止服务。无需轮询，也不影响板上作为客户端使用的 `adb` 命令。

在 MYD-LR3576J-GK 上实测过运行中双向切换。切换前先拔掉上口的线，尤其是连电脑的双公头线。米尔手册按断电换跳帽、再上电的方式操作。

## 安装

适用于米尔 Debian 镜像，要求原有的 `usbdevice.service` 和 `/usr/bin/usbdevice`。这台板只启用了 ADB。如果还配置了其他 USB Gadget 功能，它们也会跟着服务一起停。

从网口 SSH 登录，在仓库根目录执行。下面会停止当前 USB 调试连接，并把原来的开机启动改成按设备启动。

```sh
cd board/jp1-adb
sudo install -Dm644 udev/rules.d/70-jp1-adb.rules /etc/udev/rules.d/70-jp1-adb.rules
sudo install -Dm644 systemd/system/usbdevice.service.d/jp1.conf /etc/systemd/system/usbdevice.service.d/jp1.conf
sudo systemctl disable --now usbdevice.service
sudo systemctl daemon-reload
sudo udevadm control --reload-rules
sudo udevadm trigger --action=add --subsystem-match=udc --sysname-match=23000000.usb
```

## 验证

等一两秒再看。Device 模式应列出 `23000000.usb`，服务为 `active`。Host 模式下该项消失，服务为 `inactive`。两种模式下 `systemctl is-enabled usbdevice` 都会显示 `disabled`，因为启动交给了 udev。

```sh
ls /sys/class/udc
systemctl is-active usbdevice
journalctl -b -u usbdevice -n 10 --no-pager
```

这两份配置解决的是 Host 模式下反复重试。Device 模式启动时仍可能看到一次 `bcdVersion` 兼容性警告。

## 恢复米尔默认配置

先将 JP1 恢复到 1–2，再通过网口 SSH 执行。

```sh
sudo systemctl stop usbdevice.service
sudo rm -f /etc/udev/rules.d/70-jp1-adb.rules /etc/systemd/system/usbdevice.service.d/jp1.conf
sudo udevadm control --reload-rules
sudo systemctl daemon-reload
sudo systemctl enable --now usbdevice.service
```
