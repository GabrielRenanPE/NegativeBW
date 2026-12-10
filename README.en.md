# NegativeBW

[Português (Brasil)](README.md) · **English** · [Español (Latinoamérica)](README.es-419.md)

NegativeBW is an accessibility effect for KDE Plasma. It inverts the pixels under the pointer in real time while preserving the current cursor shape. A single arrow can appear white over black and black over white at the same time.

Inversion follows the enlarged arrow when you shake the pointer and Plasma activates **Shake Cursor**.

![The pointer crosses a black-and-white boundary and inverts on each side.](images/negativebw-demo.png)

## What's new in 0.3.0

- Fixes a KWin 6.8.3 crash when native Wayland applications request presentation feedback. The cursor filter uses the display's real output layer and is removed before feedback is processed.
- Adds **Always invert** to keep the inverted cursor in full screen.
- Spotify and Heroic were tested in isolated CachyOS sessions on native Wayland with the effect disabled and with the fix enabled. Chrome, Brave, and Discord were also tested with the fix enabled. KWin kept the same PID in each test session and produced no new core dumps.

## Requirements

- KDE Plasma on Wayland with KWin 6.8.3 or later and OpenGL compositing. Tested on CachyOS with KWin 6.8.3 and 6.8.4.
- A compiler with C++23 support, CMake 3.25 or later, Extra CMake Modules (ECM), and the development files for KWin, Qt 6, and the KDE Frameworks required by KWin. Use development files that match the KWin version running in your session. Rebuild the effect whenever the KWin version changes, including patch updates.

On the CachyOS test system, the headers came from `kwin`, `kconfig`, and `kcmutils`. ECM came from `extra-cmake-modules`.

## Download and install

Download the [latest release source code](https://github.com/GabrielRenanPE/NegativeBW/releases/latest) or clone the repository.

```bash
git clone https://github.com/GabrielRenanPE/NegativeBW.git
cd NegativeBW
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DKDE_INSTALL_USE_QT_SYS_PATHS=ON
cmake --build build --parallel
sudo cmake --install build
```

If you downloaded the archive, extract it, open the extracted directory, and run the three CMake commands. After upgrading a module that is already loaded, log out of Plasma and back in to load the new version.

CMake installs the compiled effect and its configuration module in the Qt 6 plug-in directory. Plasma's **Get New Effects** dialog installs scripted effect packages.

### Per-user installation

Run `./rebuild.sh` from the project directory. It builds the effect and its configuration module and installs them in `${XDG_DATA_HOME:-$HOME/.local/share}/negativebw/plugins` without `sudo`. You can pass CMake options such as `-DECM_DIR=/path/to/ECM/cmake`.

For the first installation, create `plasma-workspace/env/negativebw.sh` under `${XDG_CONFIG_HOME:-$HOME/.config}` with the contents below. Log out of Plasma and back in to apply the setting.

```sh
#!/bin/sh
export QT_PLUGIN_PATH="${XDG_DATA_HOME:-$HOME/.local/share}/negativebw/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
```

### After updating KWin

For a per-user installation, run `./rebuild.sh` again. For a system-wide installation, add `--fresh` to the first CMake command and repeat the build and install steps. CMake reports the KWin version used for the build. If the module is still loaded or the KWin process is still running the previous version, log out of Plasma and back in.

## Enable, disable, and uninstall

Open **System Settings → Desktop Effects**, enable **NegativeBW**, and click **Apply**. If System Settings was open during installation, close and reopen it.

To enable the effect from the terminal for the current session and future logins, run the following commands.

```bash
kwriteconfig6 --file kwinrc --group Plugins --key contrastcursorEnabled --type bool true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects loadEffect s contrastcursor
```

If the call returns `b false`, check whether the effect is already loaded and verify that the plug-in is in KWin's Qt 6 plug-in directory and was built for the running KWin version.

Run `journalctl --user -b -u plasma-kwin_wayland.service -g contrastcursor` to see messages about the effect in Plasma sessions started by systemd, including the expected version if KWin rejected an incompatible module.

To disable the effect, uncheck it in **Desktop Effects** and click **Apply**. To remove a system-wide installation, check `build/install_manifest.txt` and remove `contrastcursor.so` and `kwin_contrastcursor_config.so` from the listed locations. To remove a per-user installation, delete the `negativebw` directory and the `negativebw.sh` file created during installation.

## Full screen and captures

- In **Desktop Effects**, click the gear next to **NegativeBW** and select **Always invert** to keep inversion in full screen. This disables direct scanout on any display showing the inverted pointer.
- By default, the effect preserves direct scanout eligibility. When KWin finds a scene eligible for direct scanout, NegativeBW uses the native pointer on that display.
- KWin screenshots and recordings use the native pointer when the capture includes it. The displayed image uses the inverted pointer.
- The effect uses the native pointer if the output has no painting layer or if the OpenGL context cannot safely draw the mask. The lock screen also uses the native pointer.

To select **Always invert** and apply the change to the current session from the terminal, run the following commands.

```bash
kwriteconfig6 --file kwinrc --group Effect-contrastcursor --key AlwaysInvert --type bool true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects reconfigureEffect s contrastcursor
```

## License

[GPL-2.0-or-later](LICENSE).
