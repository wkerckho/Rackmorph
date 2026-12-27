# RackMorph – User Manual

*Automation made easy* – a morphing channel strip by Achtpoot Audio.

This folder is the source of the manual. The chapters are plain Markdown and read fine right here on GitHub; a PDF version is built from the same files (see [Building the PDF](#building-the-pdf)).

## Chapters

1. [Introduction](01-introduction.md)
2. [Installation and quick start](02-installation-and-quick-start.md)
3. [The header bar](03-header-bar.md)
4. [Slots](04-slots.md)
5. [The channel strip](05-channel-strip.md)
6. [FX buses](06-fx-buses.md)
7. [Timeline and morphing](07-timeline.md)
8. [Working with your DAW](08-daw.md)
9. [Recipes: what to use it for](09-recipes.md)
10. [Parameter reference](10-reference.md)

## Writing conventions

- One chapter per file, named `NN-topic.md`; the number sets the order in the PDF.
- Chapter title is the single `#` heading; use `##` and `###` below it. Headings are numbered automatically in the PDF, so do not number them by hand.
- Link to other chapters with a relative path **and an anchor**: `[Locks](07-timeline.md#locks)`. Works on GitHub, and the PDF build turns it into an internal link.
- Screenshots go in [`images/`](images/). They are generated, see [the images notes](images/README.md).
- Callouts are block quotes starting with a bold label: `> **Tip:** ...`, `> **Note:** ...`, `> **Warning:** ...`.
- Control names are written in **bold** as they appear on the panel.

## Building the PDF

One-time setup (Windows):

```powershell
winget install Typst.Typst JohnMacFarlane.Pandoc
```

Build:

```powershell
./docs/build-manual.ps1
```

The result is `docs/build/RackMorph-Manual.pdf` (not committed). The version on the title page is read from `CMakeLists.txt`. GitHub Actions builds the same PDF on every change to `docs/` and attaches it to the run; see `.github/workflows/manual.yml`.
