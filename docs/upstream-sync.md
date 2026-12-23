# Upstream sync

Lightweight workflow for pulling [keepvaibin/nebula](https://github.com/keepvaibin/nebula) into this fork without rebasing `main`.

## One-time setup

```bash
git remote add upstream https://github.com/keepvaibin/nebula.git   # if missing
git remote set-url --push upstream no_push
git fetch upstream main
```

`no_push` prevents accidental pushes to upstream.

## Sync workflow

1. On a clean tree: `./tools/sync_upstream.sh --dry-run`
2. Create the sync branch and start the merge: `./tools/sync_upstream.sh`
   - Override the branch name with `--branch sync/upstream-YYYYMMDD`.
3. Resolve conflicts. For PR #8 branding paths below, keep deletions: `git rm <path>`.
4. Build and smoke-test (Actions are off on this fork).
5. Commit the merge on the sync branch, push, open a PR into `main`.

Never rebase or force-push `main`. Merge commits on a side branch preserve fork-only history and make the next sync easier.

## Likely overlap on conflict

These files often change on both sides during sync:

- `native_settings.cpp`
- `CMakeLists.txt`
- `README.md`
- `Mario.cpp`
- `CameraDirector.cpp`

Fork-only edits there should stay minimal (see `AGENTS.md`).

## Why merge-on-branch, not rebase

Rebasing `main` rewrites published fork commits and complicates the next upstream pull. A dated `sync/upstream-*` branch plus a merge PR keeps history readable and matches how PR #8 and follow-up work landed.

## PR #8 deleted paths (keep deleted on conflicts)

Merge commit: `51bbe40a30405f27ecee869a86d14fa8448a06a6`  
Branch range for deletions: `6645ad08f`..`ba52e5f83`  
Regenerate: `git diff --diff-filter=D --name-only 6645ad08f ba52e5f83`

Non-`website/` paths (11):

```
.github/workflows/website.yml
installer/assets/nebula-1024.png
installer/assets/nebula-icon-dark.svg
installer/assets/nebula-icon-light-1024.png
installer/assets/nebula-icon-light.svg
installer/assets/nebula-icon-sheet.png
installer/assets/nebula-ios-1024.png
installer/assets/nebula.ico
platform/android/app/src/main/res/drawable-nodpi/nebula_mark.png
platform/android/app/src/main/res/drawable-nodpi/nebula_mark_mono.png
tools/generate_icons.py
```

Full list (226 paths, including the entire former `website/` tree):

```
.github/workflows/website.yml
installer/assets/nebula-1024.png
installer/assets/nebula-icon-dark.svg
installer/assets/nebula-icon-light-1024.png
installer/assets/nebula-icon-light.svg
installer/assets/nebula-icon-sheet.png
installer/assets/nebula-ios-1024.png
installer/assets/nebula.ico
platform/android/app/src/main/res/drawable-nodpi/nebula_mark.png
platform/android/app/src/main/res/drawable-nodpi/nebula_mark_mono.png
tools/generate_icons.py
website/.gitignore
website/.prettierignore
website/.prettierrc.json
website/404.html
website/README.md
website/assets/brand/nebula-icon-dark.svg
website/assets/brand/nebula-icon-light.svg
website/assets/model-sources/environment/garden/DiskGardenPlanet.dae
website/assets/model-sources/environment/honeyhive/ForestHomePlanet.dae
website/assets/model-sources/environment/honeyhive/HighLightSample.png
website/assets/model-sources/environment/honeyhive/IndBendSmple.png
website/assets/model-sources/environment/honeyhive/IndBendZara.png
website/assets/model-sources/environment/honeyhive/IndWarpTopWater.png
website/assets/model-sources/environment/honeyhive/WaterIndirect.png
website/assets/model-sources/models/HighLight3.png
website/assets/model-sources/models/StarPiece.dae
website/assets/texture-sources/environment/garden/CastleWall05.png
website/assets/texture-sources/environment/garden/EdenConcrete.png
website/assets/texture-sources/environment/garden/EdenGrass.png
website/assets/texture-sources/environment/garden/EdenGrassBorder.png
website/assets/texture-sources/environment/garden/EdenWoodPanel.png
website/assets/texture-sources/environment/garden/EdenWood_a.png
website/assets/texture-sources/environment/garden/Edenkusa.png
website/assets/texture-sources/environment/garden/EggHigh.png
website/assets/texture-sources/environment/garden/Ground001aLoop.png
website/assets/texture-sources/environment/garden/TopCastleTile.png
website/assets/texture-sources/environment/garden/Wood.png
website/assets/texture-sources/environment/garden/WoodLeaf.png
website/assets/texture-sources/environment/garden/Yane3D.png
website/assets/texture-sources/environment/garden/Z_tree2.png
website/assets/texture-sources/environment/honeyhive/Fall.png
website/assets/texture-sources/environment/honeyhive/Soil02_mip.png
website/assets/texture-sources/environment/honeyhive/Soil03.png
website/assets/texture-sources/environment/honeyhive/Soillayer03.png
website/assets/texture-sources/environment/honeyhive/StoneSlat04.png
website/assets/texture-sources/environment/honeyhive/Stone_00.png
website/assets/texture-sources/environment/honeyhive/Tree01.png
website/assets/texture-sources/environment/honeyhive/WaterBottom.png
website/assets/texture-sources/environment/honeyhive/WaterRipple.png
website/assets/texture-sources/environment/honeyhive/WaterWave.png
website/assets/texture-sources/environment/honeyhive/Wood_A_128.png
website/assets/texture-sources/environment/honeyhive/Wood_B_128.png
website/assets/texture-sources/environment/honeyhive/gras02_mip.png
website/assets/texture-sources/environment/honeyhive/gras02_mip3.png
website/assets/texture-sources/environment/honeyhive/gras_mip.png
website/assets/texture-sources/environment/honeyhive/ground03.png
website/assets/texture-sources/environment/honeyhive/honey.png
website/assets/texture-sources/environment/honeyhive/kirikabu.png
website/assets/texture-sources/environment/honeyhive/moss.png
website/assets/texture-sources/environment/honeyhive/renga06.png
website/assets/texture-sources/environment/honeyhive/rock01_32.png
website/assets/texture-sources/environment/honeyhive/soil09.png
website/assets/texture-sources/environment/honeyhive/wood06.png
website/assets/texture-sources/environment/honeyhive/wood14.png
website/assets/texture-sources/environment/honeyhive/wood15.png
website/assets/texture-sources/environment/sky/AstroDomeGalaxy.png
website/assets/texture-sources/environment/sky/AstroDomeUniverse.png
website/assets/texture-sources/nebula-word-reference.png
website/blog.css
website/content/blog/README.md
website/content/blog/blog.json
website/content/blog/nebula-v2-beta/diagnostics-1.jpg
website/content/blog/nebula-v2-beta/diagnostics-2.jpg
website/content/blog/nebula-v2-beta/frame-interpolation.jpg
website/content/blog/nebula-v2-beta/hdr-calibration.jpg
website/content/blog/nebula-v2-beta/hdr-menu.jpg
website/content/blog/nebula-v2-beta/index.md
website/content/blog/nebula-v2-beta/version.jpg
website/content/blog/nebula-v2/anti-aliasing.jpg
website/content/blog/nebula-v2/battlerock.jpg
website/content/blog/nebula-v2/benchmark-results.jpg
website/content/blog/nebula-v2/index.md
website/content/blog/nebula-v2/italian-settings.jpg
website/content/blog/nebula-v2/japanese-title.jpg
website/content/blog/nebula-v2/original-vs-nebula.jpg
website/content/blog/nebula-v2/settings-general.jpg
website/content/blog/sample-post/index.md
website/content/blog/sample-post/sample-image.jpg
website/content/blog/sample-post/sample-portrait.jpg
website/content/blog/sample-post/sample-video.mp4
website/content/downloads.json
website/content/pages.json
website/content/pages/README.md
website/content/pages/credits.json
website/content/pages/donate.json
website/content/pages/download.json
website/content/pages/guide.json
website/content/pages/help-error-codes.json
website/content/pages/help.json
website/content/pages/home.json
website/content/pages/legal.json
website/content/pages/not-found.json
website/content/pages/play-controls.json
website/content/pages/play-graphics.json
website/content/pages/play-mods.json
website/content/pages/play-saves.json
website/content/pages/play.json
website/content/pages/v2.json
website/content/site.json
website/credits/index.html
website/docs.css
website/docs.js
website/donate/index.html
website/download-stats.js
website/download/index.html
website/guide/index.html
website/help/error-codes/index.html
website/help/index.html
website/home.js
website/index.html
website/legal/index.html
website/main.js
website/package-lock.json
website/package.json
website/page-copy.js
website/play/controls/index.html
website/play/graphics/index.html
website/play/index.html
website/play/mods/index.html
website/play/saves/index.html
website/player-site.css
website/public/apple-touch-icon.png
website/public/brand-logo.png
website/public/environment/garden/CastleWall05.webp
website/public/environment/garden/DiskGardenPlanet.glb
website/public/environment/garden/EdenConcrete.webp
website/public/environment/garden/EdenGrass.webp
website/public/environment/garden/EdenGrassBorder.webp
website/public/environment/garden/EdenWoodPanel.webp
website/public/environment/garden/EdenWood_a.webp
website/public/environment/garden/Edenkusa.webp
website/public/environment/garden/EggHigh.webp
website/public/environment/garden/Ground001aLoop.webp
website/public/environment/garden/TopCastleTile.webp
website/public/environment/garden/Wood.webp
website/public/environment/garden/WoodLeaf.webp
website/public/environment/garden/Yane3D.webp
website/public/environment/garden/Z_tree2.webp
website/public/environment/honeyhive/Fall.webp
website/public/environment/honeyhive/ForestHomePlanet.glb
website/public/environment/honeyhive/Soil02_mip.webp
website/public/environment/honeyhive/Soil03.webp
website/public/environment/honeyhive/Soillayer03.webp
website/public/environment/honeyhive/StoneSlat04.webp
website/public/environment/honeyhive/Stone_00.webp
website/public/environment/honeyhive/Tree01.webp
website/public/environment/honeyhive/WaterBottom.webp
website/public/environment/honeyhive/WaterRipple.webp
website/public/environment/honeyhive/WaterWave.webp
website/public/environment/honeyhive/Wood_A_128.webp
website/public/environment/honeyhive/Wood_B_128.webp
website/public/environment/honeyhive/gras02_mip.webp
website/public/environment/honeyhive/gras02_mip3.webp
website/public/environment/honeyhive/gras_mip.webp
website/public/environment/honeyhive/ground03.webp
website/public/environment/honeyhive/honey.webp
website/public/environment/honeyhive/kirikabu.webp
website/public/environment/honeyhive/moss.webp
website/public/environment/honeyhive/renga06.webp
website/public/environment/honeyhive/rock01_32.webp
website/public/environment/honeyhive/soil09.webp
website/public/environment/honeyhive/wood06.webp
website/public/environment/honeyhive/wood14.webp
website/public/environment/honeyhive/wood15.webp
website/public/environment/sky/AstroDomeGalaxy.webp
website/public/environment/sky/AstroDomeUniverse.webp
website/public/favicon-32.png
website/public/favicon.ico
website/public/fonts/Delfino.ttf
website/public/fonts/Delfino.woff2
website/public/icon-192.png
website/public/models/StarPiece.glb
website/public/nebula-word-reference.webp
website/public/share-card.png
website/reference-ui.css
website/scripts/lib/highlight.mjs
website/scripts/lib/page-text.mjs
website/scripts/lib/site.mjs
website/scripts/make-share-card.mjs
website/scripts/optimize-images.mjs
website/scripts/optimize-models.mjs
website/scripts/render-blog.mjs
website/scripts/render-docs.mjs
website/scripts/render-pages.mjs
website/site.js
website/star-physics.js
website/style.css
website/templates/blog/index.html
website/templates/blog/post.html
website/templates/pages/credits.html
website/templates/pages/donate.html
website/templates/pages/download.html
website/templates/pages/guide.html
website/templates/pages/help-error-codes.html
website/templates/pages/help.html
website/templates/pages/home.html
website/templates/pages/legal.html
website/templates/pages/not-found.html
website/templates/pages/play-controls.html
website/templates/pages/play-graphics.html
website/templates/pages/play-mods.html
website/templates/pages/play-saves.html
website/templates/pages/play.html
website/templates/pages/v2.html
website/tests/blog-preview.test.js
website/tests/blog.test.js
website/tests/download-stats.test.js
website/tests/modding-docs.test.js
website/tests/optimized-models.test.js
website/tests/page-copy.test.js
website/tests/seo.test.js
website/tests/site-content.test.js
website/tests/star-physics.test.js
website/v2/index.html
website/vite.config.js
```
