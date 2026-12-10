# NegativeBW

[Português (Brasil)](README.md) · [English](README.en.md) · **Español**

NegativeBW es un efecto de accesibilidad para KDE Plasma. Invierte en tiempo real los píxeles debajo del puntero y conserva la forma del cursor que estás usando. La misma flecha puede verse blanca sobre negro y negra sobre blanco al mismo tiempo.

La inversión sigue la flecha ampliada cuando sacudes el puntero y Plasma activa el efecto **Shake Cursor**.

![El puntero cruza el límite entre blanco y negro e invierte su color a cada lado.](images/negativebw-demo.png)

## Novedades de la versión 0.3.0

- Corrige un fallo de KWin 6.8.3 cuando las aplicaciones nativas de Wayland solicitan confirmación de presentación de fotogramas. El filtro del cursor usa la capa real de la salida y se retira antes de procesar esa confirmación.
- Agrega la opción **Invertir siempre** para mantener el cursor invertido en pantalla completa.
- Spotify y Heroic se probaron en sesiones aisladas de CachyOS como aplicaciones nativas de Wayland, con el efecto desactivado y con la corrección activa. Chrome, Brave y Discord también se probaron con la corrección activa. KWin mantuvo el mismo PID en cada sesión de prueba y no generó nuevos volcados de memoria.

## Requisitos

- KDE Plasma en Wayland con KWin 6.8.3 o posterior y composición OpenGL. El efecto se probó en CachyOS con KWin 6.8.3 y 6.8.4.
- Un compilador compatible con C++23, CMake 3.25 o posterior, Extra CMake Modules (ECM) y los archivos de desarrollo de KWin, Qt 6 y los KDE Frameworks que requiere KWin. Usa los archivos de desarrollo que correspondan a la versión de KWin de tu sesión. Recompila el efecto cada vez que cambie la versión de KWin, incluso con las actualizaciones de corrección.

En el sistema CachyOS de prueba, los encabezados se obtuvieron de los paquetes `kwin`, `kconfig` y `kcmutils`. ECM se obtuvo del paquete `extra-cmake-modules`.

## Descargar e instalar

Descarga el [código fuente de la versión más reciente](https://github.com/GabrielRenanPE/NegativeBW/releases/latest) o clona el repositorio.

```bash
git clone https://github.com/GabrielRenanPE/NegativeBW.git
cd NegativeBW
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DKDE_INSTALL_USE_QT_SYS_PATHS=ON
cmake --build build --parallel
sudo cmake --install build
```

Si descargaste el archivo comprimido, extráelo, entra a la carpeta extraída y ejecuta los tres comandos de CMake. Si actualizas un módulo que ya está cargado, cierra la sesión de Plasma y vuelve a iniciarla para cargar la nueva versión.

CMake instala el efecto compilado y su módulo de configuración en el directorio de complementos de Qt 6. La ventana **Obtener nuevos efectos** de Plasma instala paquetes de efectos basados en scripts.

### Instalación para tu usuario

Ejecuta `./rebuild.sh` en la carpeta del proyecto. El script compila el efecto y su módulo de configuración y los instala en `${XDG_DATA_HOME:-$HOME/.local/share}/negativebw/plugins` sin usar `sudo`. Puedes pasarle opciones de CMake como `-DECM_DIR=/ruta/a/ECM/cmake`.

En la primera instalación, crea el archivo `plasma-workspace/env/negativebw.sh` en `${XDG_CONFIG_HOME:-$HOME/.config}` con este contenido. Cierra la sesión de Plasma y vuelve a iniciarla para aplicar la configuración.

```sh
#!/bin/sh
export QT_PLUGIN_PATH="${XDG_DATA_HOME:-$HOME/.local/share}/negativebw/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
```

### Después de actualizar KWin

Si instalaste el efecto para tu usuario, vuelve a ejecutar `./rebuild.sh`. Si lo instalaste para todo el sistema, agrega `--fresh` al primer comando de CMake y repite los pasos de compilación e instalación. CMake indica la versión de KWin usada al compilar. Si el módulo sigue cargado o el proceso de KWin sigue ejecutando la versión anterior, cierra la sesión de Plasma y vuelve a iniciarla.

## Activar, desactivar y desinstalar

Abre **Preferencias del sistema → Efectos del escritorio**, activa **NegativeBW** y haz clic en **Aplicar**. Si Preferencias del sistema estaba abierto durante la instalación, ciérralo y vuelve a abrirlo.

Para activar el efecto desde la terminal en la sesión actual y en futuros inicios de sesión, ejecuta los siguientes comandos.

```bash
kwriteconfig6 --file kwinrc --group Plugins --key contrastcursorEnabled --type bool true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects loadEffect s contrastcursor
```

Si la llamada devuelve `b false`, verifica si el efecto ya está cargado, si el complemento está en el directorio de Qt 6 que usa KWin y si se compiló para la versión de KWin en ejecución.

Ejecuta `journalctl --user -b -u plasma-kwin_wayland.service -g contrastcursor` para ver mensajes del efecto en sesiones de Plasma iniciadas por systemd, incluida la versión esperada si KWin rechazó un módulo incompatible.

Para desactivar el efecto, desmárcalo en **Efectos del escritorio** y haz clic en **Aplicar**. Para eliminar una instalación del sistema, consulta `build/install_manifest.txt` y elimina `contrastcursor.so` y `kwin_contrastcursor_config.so` de las ubicaciones que indica el archivo. Para eliminar una instalación por usuario, borra la carpeta `negativebw` y el archivo `negativebw.sh` creados durante la instalación.

## Pantalla completa y capturas

- En **Efectos del escritorio**, haz clic en el engrane junto a **NegativeBW** y activa **Invertir siempre** para mantener la inversión en pantalla completa. Esto desactiva la presentación directa (*direct scanout*) en cualquier monitor que muestre el puntero invertido.
- Por defecto, el efecto permite la presentación directa. Cuando KWin encuentra una escena apta para la presentación directa, NegativeBW usa el puntero nativo en ese monitor.
- Las capturas y grabaciones de KWin muestran el puntero nativo cuando está habilitada la opción de incluirlo. La imagen que ves en el monitor muestra el puntero invertido.
- El efecto usa el puntero nativo si la salida no tiene una capa de renderizado o si el contexto de OpenGL no permite dibujar la máscara de forma segura. La pantalla de bloqueo también usa el puntero nativo.

Para seleccionar **Invertir siempre** y aplicar el cambio a la sesión actual desde la terminal, ejecuta los siguientes comandos.

```bash
kwriteconfig6 --file kwinrc --group Effect-contrastcursor --key AlwaysInvert --type bool true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects reconfigureEffect s contrastcursor
```

## Licencia

[GPL-2.0-or-later](LICENSE).
