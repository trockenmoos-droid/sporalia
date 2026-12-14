#!/usr/bin/env python3
"""Render DEVLOG.md to a printable PDF for the release package.

Styled after the trockenmoos site: lichen paper, deep moss ink, ochre
accents. Light background on purpose — the plugin is dark, a document to
read and print is not.

    python3 tools/devlog_pdf.py DEVLOG.md SPORALIA_Development_Log.pdf
"""
import re
import sys
from pathlib import Path

import markdown
from playwright.sync_api import sync_playwright

CSS = """
@page { size: A4; margin: 20mm 18mm 18mm; }
:root {
  --ink:   #22301F;
  --moss:  #5E6A42;
  --ochre: #B07D2A;
  --paper: #FBFBF7;
  --panel: #F1F2E8;
  --line:  #D5D9C6;
}
* { box-sizing: border-box; }
body {
  margin: 0; background: var(--paper); color: var(--ink);
  font: 400 10.5pt/1.55 "Source Serif 4", Georgia, "Times New Roman", serif;
  -webkit-font-smoothing: antialiased;
}
h1, h2, h3 { font-family: "Big Shoulders Display", "Arial Narrow", Helvetica, sans-serif;
             letter-spacing: .01em; }

/* title page */
.cover { height: 247mm; display: flex; flex-direction: column; justify-content: space-between;
         page-break-after: always; }
.cover .top .kicker { font: 700 9pt/1 "Arial Narrow", sans-serif; letter-spacing: .28em;
                      text-transform: uppercase; color: var(--ochre); }
.cover h1 { font-size: 58pt; line-height: .92; margin: 6mm 0 4mm; font-weight: 800;
            text-transform: lowercase; letter-spacing: -.01em; }
.cover .sub { font-size: 14pt; font-style: italic; color: var(--moss); margin: 0; }
.cover .rule { height: 3px; background: var(--ochre); width: 64mm; margin: 7mm 0; }
.cover .blurb { font-size: 11pt; max-width: 105mm; color: var(--ink); }
.cover .spores { margin: 10mm 0 0; }
.cover .foot { font-size: 9pt; color: var(--moss); border-top: 1px solid var(--line);
               padding-top: 4mm; }
.cover .foot b { color: var(--ink); font-weight: 600; }

h2 { font-size: 19pt; font-weight: 800; margin: 9mm 0 3mm; padding-bottom: 1.5mm;
     border-bottom: 2px solid var(--ink); page-break-after: avoid; }
h3 { font-size: 13pt; font-weight: 800; margin: 6mm 0 2mm; color: var(--moss);
     page-break-after: avoid; }
p  { margin: 0 0 3mm; orphans: 2; widows: 2; }
ul, ol { margin: 0 0 3mm; padding-left: 6mm; }
li { margin-bottom: 1.2mm; }
strong { font-weight: 600; }
hr { border: 0; border-top: 1px solid var(--line); margin: 7mm 0; }

/* a measured claim, pulled out */
blockquote { margin: 4mm 0; padding: 3mm 5mm; background: var(--panel);
             border-left: 3px solid var(--ochre); page-break-inside: avoid; }
blockquote p { margin: 0 0 2mm; }
blockquote p:last-child { margin: 0; }

table { border-collapse: collapse; width: 100%; margin: 4mm 0; font-size: 9.5pt;
        page-break-inside: avoid; }
th { text-align: left; font-family: "Arial Narrow", sans-serif; font-weight: 700;
     font-size: 9pt; letter-spacing: .06em; text-transform: uppercase; color: var(--moss);
     border-bottom: 1.5px solid var(--ink); padding: 1.5mm 3mm 1.5mm 0; }
td { border-bottom: 1px solid var(--line); padding: 1.5mm 3mm 1.5mm 0; vertical-align: top; }
code { font-family: "DejaVu Sans Mono", Consolas, monospace; font-size: 9pt;
       background: var(--panel); padding: 0 1mm; border-radius: 2px; }

/* keep a stage heading with the text under it */
h2 + p, h3 + p { page-break-before: avoid; }
"""

HTML = """<!doctype html>
<html lang="de"><head><meta charset="utf-8"><title>{title}</title>
<style>{css}</style></head>
<body>
<section class="cover">
  <div class="top">
    <div class="kicker">trockenmoos audio plugins</div>
    <h1>sporalia</h1>
    <p class="sub">Entwicklungslog</p>
    <div class="rule"></div>
    <p class="blurb">{blurb}</p>
    <div class="spores">{spores}</div>
  </div>
  <div class="foot">
    <b>Granularer Synthesizer</b> · VST3 / AU / LV2 · Windows, macOS, Linux<br>
    v{VERSION} · 14. Dezember 2026 · erschienen am 3. Adventsonntag<br>
    Code geschrieben mit Claude (Opus 5) · www.trockenmoos.com/plugins
  </div>
</section>
{body}
</body></html>
"""


VERSION = re.search(
    r"project\(Sporalia VERSION ([0-9.]+)\)",
    (Path(__file__).resolve().parent.parent / "CMakeLists.txt").read_text(),
).group(1)


def spore_field(width=460, height=300, seed=7):
    """A drift of spores for the cover, echoing the plugin's display.

    Deterministic, so the cover is the same every build."""
    import random
    rng = random.Random(seed)
    out = [f'<svg viewBox="0 0 {width} {height}" width="100%" '
           f'xmlns="http://www.w3.org/2000/svg">']

    # a few grains carry a ring, as they do in the plugin
    for _ in range(190):
        # denser low and left, thinning upward: a cloud rising off the ground
        x = rng.random() ** 0.75 * width
        y = height - (rng.random() ** 1.9) * height
        r = 0.7 + rng.random() ** 2 * 2.6
        a = 0.12 + (1 - y / height) * 0.55 * rng.random()
        col = "#B07D2A" if rng.random() < 0.08 else "#5E6A42"
        out.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r:.2f}" '
                   f'fill="{col}" opacity="{a:.2f}"/>')
        if r > 2.2 and rng.random() < 0.3:
            out.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r*2.8:.2f}" '
                       f'fill="none" stroke="{col}" stroke-width=".4" '
                       f'opacity="{a*0.5:.2f}"/>')

    out.append('</svg>')
    return "".join(out)


def main() -> int:
    src = Path(sys.argv[1] if len(sys.argv) > 1 else "DEVLOG.md")
    out = Path(sys.argv[2] if len(sys.argv) > 2 else "SPORALIA_Development_Log.pdf")

    text = src.read_text(encoding="utf-8")

    # The cover carries the title and the standfirst, so drop them from the body.
    text = re.sub(r"^#\s+.*?\n", "", text, count=1)
    text = re.sub(r"^\*\*trockenmoos.*?\n", "", text, count=1, flags=re.M)

    blurb = ("Wie aus einem Bild ein granularer Synthesizer wurde: was gebaut "
             "wurde, was dabei schiefging, und welche Messung jeweils die "
             "Entscheidung getroffen hat.")

    body = markdown.markdown(text, extensions=["tables", "sane_lists"])
    # Cover and body are printed separately: Chromium's footer template has no
    # way to skip the first page, and a page number on the cover looks unfinished.
    cover_html = HTML.format(title="SPORALIA — Entwicklungslog", css=CSS,
                             blurb=blurb, spores=spore_field(), body="",
                             VERSION=VERSION)
    body_html = HTML.format(title="SPORALIA — Entwicklungslog", css=CSS,
                            blurb="", spores="", body=body, VERSION=VERSION)
    body_html = re.sub(r'<section class="cover">.*?</section>', "",
                       body_html, flags=re.S)

    margins = {"top": "20mm", "bottom": "18mm", "left": "18mm", "right": "18mm"}
    footer = ('<div style="width:100%;font:8pt Georgia,serif;color:#5E6A42;'
              'padding:0 18mm;display:flex;justify-content:space-between;">'
              f'<span>SPORALIA — Entwicklungslog · v{VERSION}</span>'
              '<span class="pageNumber"></span></div>')

    parts = []
    with sync_playwright() as pw:
        browser = pw.chromium.launch()
        for name, html, with_footer in (("cover", cover_html, False),
                                        ("body", body_html, True)):
            tmp = out.with_suffix(f".{name}.tmp.html")
            tmp.write_text(html, encoding="utf-8")
            pdf = out.with_suffix(f".{name}.tmp.pdf")

            pg = browser.new_page()
            pg.goto(tmp.resolve().as_uri(), wait_until="networkidle")
            pg.pdf(path=str(pdf), format="A4", print_background=True,
                   margin=margins, display_header_footer=with_footer,
                   header_template="<div></div>",
                   footer_template=footer if with_footer else "<div></div>")
            pg.close()

            parts.append(pdf)
            tmp.unlink(missing_ok=True)
        browser.close()

    import pypdf
    writer = pypdf.PdfWriter()
    for pdf in parts:
        for pg_ in pypdf.PdfReader(str(pdf)).pages:
            writer.add_page(pg_)
    writer.add_metadata({"/Title": "SPORALIA — Entwicklungslog",
                         "/Author": "trockenmoos",
                         "/Subject": f"Granularer Synthesizer, v{VERSION}"})
    with open(out, "wb") as fh:
        writer.write(fh)

    for pdf in parts:
        pdf.unlink(missing_ok=True)
    print(f"wrote {out} ({out.stat().st_size // 1024} KB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
