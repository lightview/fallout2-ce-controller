> Historical notes for build 59. Permission for the graphics was subsequently granted for this project. See [NOTICE.md](../NOTICE.md).

# Build 59 release checks

The preview workflow is `.github/workflows/controller-preview.yml`.
The former upstream CI is retained as a manually triggered workflow; its retired
platform matrix is not the release verification path for this fork.
`controller-` release tags are excluded from the old upstream publishing workflow
so publishing this preview does not attach untested Android/iOS builds.

Run `bash tools/check-controller.sh` on Linux with C++17, Python 3 and SDL2 headers.
The script compiles and executes 19 checks (18 headless harnesses and a translation-format check) against real modules or
extracted native function bodies. These cover bilingual Help, UI input edges,
name entry, animation timing, skills/tools, ground loot, inventory/category UI,
theft reactions, combat targets and exit checks, reload AP, and sneak movement.

Help covers English/Russian, all pages, 640×480 and 1280×800 geometry, language
save failure, window failure and restoration of modal state. It uses window/font
and input doubles; it does not verify the appearance of installed game fonts.

Before public publication, manually check:

- A clean English game installation: AUTO labels in English; inventory, barter,
  Skilldex, character creation, name dialog, View targets and R3 speed UI.
- A Russian installation: AUTO labels in Russian; switching to English and back;
  language survives a normal relaunch and other settings are retained.
- F1, main-menu View/mouse Help and L5 Help; page navigation; closing while buttons
  are held must not trigger gameplay actions or mouse clicks.
- The existing combat/loot/skill shortcuts after entering and closing Help.
- Linux/Deck installation from the package with native launch/working directory.
- Windows and macOS startup and controller mapping: CI compilation is not runtime
  certification. No platform has received a full build59 campaign playthrough.
- Record permission or replace the borrowed Inventory Filter artwork before making
  this draft or its asset-containing repository history public (see NOTICE.md).

Workflow URLs, checksums and exact package commit are recorded with the release.

## Final result — 11 December 2026

- Compiled source: `bd97e37030168f6570e956a895017490f60e1173`.
- [Final workflow](https://github.com/lightview/fallout2-steamdeck/actions/runs/48745058923): Linux, Windows and macOS jobs all succeeded.
- All 19 checks passed, including actual mutating dialogue word-wrap with read-only
  English/Russian labels and a wide font. Both macOS architectures passed lipo verification.
- Release archives for Linux x86_64, Windows x64 and macOS universal were downloaded
  back from GitHub and checked against SHA256SUMS. Manifests, EN/RU guides,
  dependency notices, executable permissions and ELF/PE/Mach-O architectures passed.
- `controller-v0.1.0-alpha.1` points to the exact compiled source above. Subsequent
  main-branch documentation updates do not alter the compiled C++ source.
- [Preview release](https://github.com/lightview/fallout2-steamdeck/releases) remains draft and the repository remains private.
  The borrowed artwork terms in NOTICE.md and manual gameplay QA remain unresolved.
- Deck was offline; no remote game launch, stop, or binary replacement was performed.
