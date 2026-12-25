# SBOS — Single Board Operating System

Independent Linux-based boot and recovery environment for single-board computers. First target: Orange Pi 3B v2.1 (RK3566). Goal: autonomous operation from 16 MiB SPI NOR, independent of removable OS storage. No working firmware yet.

Initial milestone: boot from SD without NVMe, display a menu over HDMI, discover storage and qualify kexec. SPI writes are out of scope until recovery, layout and image size are verified.

[Русский](README.ru.md) | [Roadmap](ROADMAP.md) | [Board profile](boards/orangepi-3b/README.md)

Original SBOS code: MIT. Imported components retain their licenses.
