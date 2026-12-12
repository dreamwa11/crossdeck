"""Demo EPUBs for screenshots: four public-domain titles with covers drawn
here and filler chapters (not the novels' text). Writes qa/seed/books/books/."""
import io, math, random, sys, zipfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT = Path(sys.argv[1] if len(sys.argv) > 1 else "qa/seed/books/books")
SERIF = "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf"
SERIF_R = "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf"

def font(path, size):
    return ImageFont.truetype(path, size)

def centered(d, y, text, f, fill):
    w = d.textlength(text, font=f)
    d.text(((600 - w) / 2, y), text, font=f, fill=fill)

def frame(d, ink):
    d.rectangle([24, 24, 575, 875], outline=ink, width=6)
    d.rectangle([40, 40, 559, 859], outline=ink, width=2)

def cover_alice():
    im = Image.new("L", (600, 900), 245); d = ImageDraw.Draw(im); frame(d, 20)
    # A playing card, tilted, with a heart.
    card = Image.new("L", (240, 340), 0); cd = ImageDraw.Draw(card)
    cd.rounded_rectangle([0, 0, 239, 339], 22, fill=255, outline=20, width=6)
    cd.ellipse([52, 110, 122, 180], fill=20); cd.ellipse([118, 110, 188, 180], fill=20)
    cd.polygon([(56, 158), (184, 158), (120, 250)], fill=20)
    cd.text((20, 14), "Q", font=font(SERIF, 44), fill=20)
    mask = Image.new("L", (240, 340), 0); ImageDraw.Draw(mask).rounded_rectangle([0, 0, 239, 339], 22, fill=255)
    card = card.rotate(-12, expand=True, fillcolor=0); mask = mask.rotate(-12, expand=True, fillcolor=0)
    im.paste(card, (175, 330), mask)
    centered(d, 90, "ALICE'S", font(SERIF, 54), 20)
    centered(d, 150, "ADVENTURES IN", font(SERIF, 34), 20)
    centered(d, 196, "WONDERLAND", font(SERIF, 54), 20)
    centered(d, 770, "LEWIS CARROLL", font(SERIF_R, 32), 20)
    return im

def cover_dracula():
    im = Image.new("L", (600, 900), 15); d = ImageDraw.Draw(im); frame(d, 230)
    d.ellipse([330, 230, 490, 390], fill=235)
    # A castle on a hill.
    d.polygon([(40, 720), (160, 560), (300, 600), (450, 520), (560, 720)], fill=60)
    for x, w, h in [(250, 50, 200), (310, 70, 250), (390, 50, 180)]:
        d.rectangle([x, 560 - h + 100, x + w, 640], fill=5)
        for k in range(0, w, 16): d.rectangle([x + k, 560 - h + 88, x + k + 8, 560 - h + 100], fill=5)
    d.rectangle([340, 470, 350, 490], fill=235)
    centered(d, 90, "DRACULA", font(SERIF, 72), 235)
    centered(d, 780, "BRAM STOKER", font(SERIF_R, 32), 235)
    return im

def cover_kim():
    im = Image.new("L", (600, 900), 240); d = ImageDraw.Draw(im); frame(d, 25)
    for r in range(150, 40, -22): d.ellipse([300 - r, 420 - r, 300 + r, 420 + r], outline=25, width=4)
    d.ellipse([255, 375, 345, 465], fill=25)
    d.polygon([(40, 700), (170, 520), (250, 610), (360, 470), (560, 700)], fill=25)
    d.polygon([(330, 505), (360, 470), (392, 510)], fill=240)
    centered(d, 100, "KIM", font(SERIF, 110), 25)
    centered(d, 770, "RUDYARD KIPLING", font(SERIF_R, 32), 25)
    return im

def cover_middlemarch():
    im = Image.new("L", (600, 900), 250); d = ImageDraw.Draw(im); frame(d, 30)
    # An arched window, panes, and a vine.
    d.rectangle([190, 330, 410, 640], outline=30, width=8)
    d.pieslice([190, 220, 410, 440], 180, 360, outline=30, width=8)
    d.line([300, 230, 300, 640], fill=30, width=6); d.line([190, 480, 410, 480], fill=30, width=6)
    for i in range(14):
        a = i * 0.5; x = 150 + int(18 * math.sin(a)); y = 640 - i * 30
        d.ellipse([x - 12, y - 7, x + 12, y + 7], fill=30)
    centered(d, 96, "MIDDLEMARCH", font(SERIF, 58), 30)
    centered(d, 770, "GEORGE ELIOT", font(SERIF_R, 32), 30)
    return im

BOOKS = [
    ("alice", "Alice's Adventures in Wonderland", "Lewis Carroll", cover_alice),
    ("dracula", "Dracula", "Bram Stoker", cover_dracula),
    ("kim", "Kim", "Rudyard Kipling", cover_kim),
    ("middlemarch", "Middlemarch", "George Eliot", cover_middlemarch),
]

SENTENCES = [
    "The afternoon went slowly, the way afternoons do when nothing is expected of them.",
    "Somewhere a door closed, and the house settled back into its quiet.",
    "It was not the first time the road had seemed longer going home.",
    "She wrote the date at the top of the page and then, for a long while, nothing else.",
    "The letter had been read so often that the folds were soft as cloth.",
    "Rain came in from the west and stayed, polite and endless.",
    "He counted the coins twice, as if a third time might change the answer.",
    "Nobody in the village could say when the old bridge had last been mended.",
    "There is a kind of tiredness that sleep does not reach.",
    "The candle guttered, steadied, and went on with its work.",
    "Every map is a promise that somebody has been there before you.",
    "They spoke of small things, because the large ones would not fit in the room.",
]

def chapter_html(title, n, rng):
    paras = []
    for _ in range(14):
        paras.append("<p>" + " ".join(rng.choice(SENTENCES) for _ in range(5)) + "</p>")
    return f"""<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE html><html xmlns="http://www.w3.org/1999/xhtml"><head><title>{title}</title></head>
<body><h2>Chapter {n}</h2>{''.join(paras)}</body></html>"""

def build(slug, title, author, draw):
    rng = random.Random(slug)
    cover = io.BytesIO(); draw().convert("L").save(cover, "JPEG", quality=88)
    chapters = 12
    items = "".join(f'<item id="c{i}" href="c{i}.xhtml" media-type="application/xhtml+xml"/>' for i in range(1, chapters + 1))
    spine = "".join(f'<itemref idref="c{i}"/>' for i in range(1, chapters + 1))
    nav = "".join(f'<li><a href="c{i}.xhtml">Chapter {i}</a></li>' for i in range(1, chapters + 1))
    opf = f"""<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
<dc:identifier id="id">crossdeck-demo-{slug}</dc:identifier><dc:title>{title.replace("'", "&#39;")}</dc:title>
<dc:creator>{author}</dc:creator><dc:language>en</dc:language><meta name="cover" content="cover"/>
<meta property="dcterms:modified">2026-12-01T00:00:00Z</meta></metadata>
<manifest><item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>
<item id="cover" href="cover.jpg" media-type="image/jpeg" properties="cover-image"/>{items}</manifest>
<spine>{spine}</spine></package>"""
    OUT.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(OUT / f"{slug}.epub", "w") as z:
        z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        z.writestr("META-INF/container.xml", '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>', compress_type=zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/content.opf", opf, compress_type=zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/nav.xhtml", f'<?xml version="1.0" encoding="utf-8"?><!DOCTYPE html><html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops"><head><title>Contents</title></head><body><nav epub:type="toc"><ol>{nav}</ol></nav></body></html>', compress_type=zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/cover.jpg", cover.getvalue(), compress_type=zipfile.ZIP_STORED)
        for i in range(1, chapters + 1):
            z.writestr(f"OEBPS/c{i}.xhtml", chapter_html(title, i, rng), compress_type=zipfile.ZIP_DEFLATED)

for b in BOOKS: build(*b)
print("wrote", len(BOOKS), "books to", OUT)
