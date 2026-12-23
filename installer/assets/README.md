# Installer asset placeholders

Upstream Nebula brand artwork (icons, logos, and marketing art by laihco) is not shipped in this fork.

These files are **minimal unbranded placeholders** so Windows installer tooling (and other upstream package scripts that still reference them) can build:

| File | Use |
|------|-----|
| `app-placeholder.ico` | Windows `.exe` resources (CMake `nebula_file_details`, `installer/build-native-setup.ps1`) |
| `app-placeholder.png` | Placeholder menu icon used by upstream Linux packaging scripts (`installer/package-linux.sh`) |

Replace them with your own artwork if you publish builds; do not commit upstream Nebula brand files here.