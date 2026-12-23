# Installer asset placeholders

Upstream Nebula brand artwork (icons, logos, and marketing art by laihco) is not shipped in this fork.

These files are **minimal unbranded placeholders** so Windows installers, Linux packages, and other tooling that require an icon file still build:

| File | Use |
|------|-----|
| `app-placeholder.ico` | Windows `.exe` resources (CMake `nebula_file_details`, `installer/build-native-setup.ps1`) |
| `app-placeholder.png` | Linux menu / AppImage icon (`installer/package-linux.sh`) |

Replace them with your own artwork if you publish builds; do not commit upstream Nebula brand files here.