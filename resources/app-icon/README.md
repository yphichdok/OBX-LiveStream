# App icon (OBX LIVESTREAM)

**Put your app logo/icon here.**

## macOS (.app bundle)

- **File name:** `OBX_LIVESTREAM_LOGO.icns` (used by CMake and Info.plist)
- **Format:** macOS icon set (`.icns`)
- **Location:** this folder: `resources/app-icon/OBX_LIVESTREAM_LOGO.icns`

The icon will be used for the application in the Dock, Finder, and when switching apps.

### Creating OBX_LIVESTREAM_LOGO.icns from a PNG

1. Create an iconset folder with the required sizes (e.g. in Terminal):

   ```bash
   mkdir AppIcon.iconset
   # Then add PNGs: icon_16x16.png, icon_32x32.png, icon_128x128.png, icon_256x256.png, icon_512x512.png, icon_1024x1024.png
   # (and @2x variants if you have them)
   ```

2. Or use a single 1024×1024 PNG and generate all sizes (e.g. with ImageMagick or an online tool).

3. Convert to .icns:

   ```bash
   iconutil -c icns AppIcon.iconset -o OBX_LIVESTREAM_LOGO.icns
   ```

4. Copy `OBX_LIVESTREAM_LOGO.icns` into this folder:  
   `OBX LIVESTREAM/resources/app-icon/OBX_LIVESTREAM_LOGO.icns`

5. Rebuild the project. The app bundle will show your icon.

## Optional: icon for use inside the UI

If you want the same image for window title bars or About dialog, you can also add a PNG (e.g. `logo.png`) to `resources/icons/` and reference it from the Qt resource file `resources/resources.qrc`.
