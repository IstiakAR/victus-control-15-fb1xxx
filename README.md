# victus-control

## Quick Install
```bash
curl -fsSL https://raw.githubusercontent.com/Batuhan4/victus-control/main/bootstrap.sh | bash
```
The bootstrap script downloads the current `main` branch into a temporary directory and runs `install.sh`.
Fan control and keyboard lighting for HP Victus / Omen laptops on Linux. `victus-control` provides fan mode control, a privileged backend, and a GTK4 desktop app.

> [!WARNING]
> Validated primarily on **HP Victus 16-s00xxxx** and contributor-tested on Fedora/Arch variants listed in PRs and issues. Other models may work but are not guaranteed. Monitor thermals carefully. On **HP Victus 15 fa0xxx**, manual fan speeds appear unsupported; only `MAX`, `AUTO`, and Better Auto are known to behave.

## Why victus-control
- **Keyboard lighting** supports single-zone RGB colour and brightness on compatible hardware.

## Support Matrix
- **Main installer**: Arch-based distros and Fedora.
- **Desktop app**: GTK4 app installed by the main project installer.

## System Requirements
- 64-bit Linux with `systemd`.
- Supported installer targets:
  - Arch-based distros via `pacman`
  - Fedora via `dnf`
- Root privileges for installing the DKMS module, sudoers rules, and systemd units.

## Install & Update
### Bootstrap one-liner
```bash
curl -fsSL https://raw.githubusercontent.com/Batuhan4/victus-control/main/bootstrap.sh | bash
```
Use this if you want a temporary checkout and the shortest install path.

### Git clone installer
```bash
git clone https://github.com/Batuhan4/victus-control.git
cd victus-control
sudo ./install.sh
```
The wrapper routes to `arch-install.sh` or `fedora-install.sh` based on your OS.

### Fedora notes
- Validated by contributors on `HP Victus 16-S0046NT` with Fedora 43.
- The Fedora installer now verifies that the patched `hp_wmi` module is actually active before starting the backend.
- If you recently updated the kernel, reboot first so the running kernel matches the installed `kernel-devel` package.

The installer handles dependency install, user/group creation, DKMS module registration, build + install, and restarts `victus-backend.service`. Log out/in afterwards so your user joins the `victus` group.

### Background services
- `victus-healthcheck.service` runs during boot to ensure the patched `hp-wmi` DKMS module is built for the current kernel and that `hp_wmi` is loaded before the backend starts.
- `victus-backend.service` launches automatically at boot, stays active 24/7, and keeps Better Auto applied even when no UI client is connected—so fan tweaks persist without needing to open the app.

## Daily Usage
- Launch the GTK app (`victus-control`) or use the CLI client (`test_backend.py`).
- Mode controls offer `AUTO`, `MAX`, and `OFF`:
  - *OFF* attempts manual mode with 0 RPM targets for both fans; the backend automatically restores *AUTO* if CPU/GPU temperature reaches 60 °C or a temperature sensor becomes unavailable. Some firmware may clamp the fans to minimum RPM or not expose manual targets at all.
- Keyboard tab exposes RGB colour + brightness controls.
- Backend status: `systemctl status victus-backend.service` (logs via `journalctl -u victus-backend`).

## Developing
```bash
meson setup build --prefix=/usr
meson compile -C build
sudo meson install -C build
```
- Smoke test (requires backend running): `python test_backend.py`.
- The installer fetches `hp-wmi-fan-and-backlight-control`; it’s git-ignored to keep the repo lean.

## Troubleshooting
- **Fans ignore commands**: ensure the DKMS module is loaded (`dkms status | grep hp-wmi-fan-and-backlight-control`, `modprobe --show-depends hp_wmi | tail -n1` should point at `/extra/hp-wmi.ko.xz`).
- **Permission errors**: confirm `victus` group membership (`groups $USER`), then re-run the installer or `sudo usermod -aG victus $USER`.
- **Socket missing**: `sudo systemd-tmpfiles --create`; `sudo systemctl restart victus-backend.service`.
- **Uninstall**: `sudo systemctl disable --now victus-backend` and `sudo dkms remove hp-wmi-fan-and-backlight-control/0.0.2 --all`.

## Contributing
See `AGENTS.md` for coding style, testing, and PR expectations. Hardware validation notes are welcome in PR descriptions.

## License
GPLv3. See `LICENSE` for the full text.
