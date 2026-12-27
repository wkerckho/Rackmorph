// Styling for the PDF manual. Included into Pandoc's Typst template (--include-in-header).
// Markdown stays plain; everything visual lives here.

#let accent = rgb("#b5651d")   // amber, like slot 1
#let ink = rgb("#1b1b1b")
// Only fonts bundled with Typst, so the PDF looks the same locally and on CI. To use another font, install it
// on both and change it here.
#let sans = "Libertinus Serif"
#let mono = "DejaVu Sans Mono"

#set page(
  paper: "a4",
  margin: (x: 2.2cm, top: 2.4cm, bottom: 2.2cm),
  header: context {
    if counter(page).get().first() > 1 [
      #set text(8pt, fill: luma(110), font: sans)
      RackMorph – User Manual #h(1fr) Achtpoot Audio
      #v(-4pt)
      #line(length: 100%, stroke: 0.4pt + luma(200))
    ]
  },
  footer: context {
    if counter(page).get().first() > 1 [
      #set text(8pt, fill: luma(110), font: sans)
      #h(1fr) #counter(page).display()
    ]
  },
)

#set text(font: ("Libertinus Serif", "New Computer Modern"), size: 10pt, fill: ink)
#set par(justify: true, leading: 0.65em)
#show link: set text(fill: accent)
#show raw: set text(font: mono, size: 9pt)
#show raw.where(block: true): it => block(
  fill: luma(245), inset: 8pt, radius: 3pt, width: 100%, it)
#show raw.where(block: false): box.with(
  fill: luma(242), inset: (x: 3pt), outset: (y: 3pt), radius: 2pt)

// Headings: sans-serif, level-1 chapters start on a new page.
#show heading: set text(font: sans, weight: "semibold", fill: ink)
#show heading.where(level: 1): it => {
  pagebreak(weak: true)
  text(size: 22pt, fill: accent, it)
  v(0.5cm)
}
#show heading.where(level: 2): set block(above: 1.6em, below: 0.8em)
#show heading.where(level: 2): set text(size: 14pt)
#show heading.where(level: 3): set text(size: 11.5pt)

// Tables: light grid, header row emphasised, zebra stripes.
#set table(
  align: left,
  stroke: (x, y) => (bottom: 0.4pt + luma(200)),
  fill: (x, y) => if y == 0 { luma(235) } else if calc.odd(y) { luma(250) },
  inset: (x: 6pt, y: 5pt),
)
#show table: set text(size: 9.5pt)
#show table.cell.where(y: 0): set text(weight: "bold", font: sans, size: 9pt)

// Block quotes double as callouts ("> **Note:** ...").
#show quote.where(block: true): it => block(
  fill: rgb("#fbf3ea"), stroke: (left: 2.5pt + accent),
  inset: (x: 10pt, y: 8pt), width: 100%, it.body)

// Figures: images never overflow the text block, captions in small sans.
#show figure: set block(breakable: false, above: 1.4em, below: 1.4em)
#show figure.caption: set text(size: 9pt, font: sans, fill: luma(90))
#show image: set image(width: auto)
