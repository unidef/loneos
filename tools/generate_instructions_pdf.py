import re
import sys


def _escape_pdf_text(s: str) -> str:
    return s.replace('\\', r'\\').replace('(', r'\(').replace(')', r'\)')


def _wrap_line(text: str, width: int = 92):
    words = text.split()
    if not words:
        return [""]
    lines = []
    current = words[0]
    for word in words[1:]:
        candidate = current + " " + word
        if len(candidate) <= width:
            current = candidate
        else:
            lines.append(current)
            current = word
    lines.append(current)
    return lines


def _render_markdown_as_plain(md: str):
    out = []
    for raw in md.splitlines():
        line = raw.rstrip()
        if line.startswith("#"):
            line = re.sub(r"^#+\s*", "", line).upper()
            out.append(line)
            out.append("")
            continue
        line = line.replace("`", "")
        if line.startswith("- "):
            line = "• " + line[2:]
        wrapped = _wrap_line(line)
        out.extend(wrapped)
    return out


def build_simple_pdf(lines, output_path):
    page_width = 612
    page_height = 792
    left = 54
    top = 740
    line_height = 14

    pages = []
    cur = []
    y = top
    for line in lines:
        if y < 54:
            pages.append(cur)
            cur = []
            y = top
        cur.append((left, y, line))
        y -= line_height
    if cur:
        pages.append(cur)

    objects = []

    catalog_id = 1
    pages_id = 2
    font_id = 3

    page_ids = []
    content_ids = []
    next_id = 4
    for _ in pages:
        page_ids.append(next_id)
        next_id += 1
        content_ids.append(next_id)
        next_id += 1

    objects.append((catalog_id, "<< /Type /Catalog /Pages 2 0 R >>"))

    kids = " ".join(f"{pid} 0 R" for pid in page_ids)
    objects.append((pages_id, f"<< /Type /Pages /Count {len(page_ids)} /Kids [{kids}] >>"))

    objects.append((font_id, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>"))

    for idx, page in enumerate(pages):
        pid = page_ids[idx]
        cid = content_ids[idx]
        page_obj = (
            "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] "
            f"/Resources << /Font << /F1 {font_id} 0 R >> >> /Contents {cid} 0 R >>"
        )
        objects.append((pid, page_obj))

        content_lines = ["BT", "/F1 11 Tf"]
        for x, y, text in page:
            escaped = _escape_pdf_text(text)
            content_lines.append(f"1 0 0 1 {x} {y} Tm ({escaped}) Tj")
        content_lines.append("ET")
        stream = "\n".join(content_lines).encode("latin-1", errors="replace")
        content_obj = (
            f"<< /Length {len(stream)} >>\nstream\n" + stream.decode("latin-1") + "\nendstream"
        )
        objects.append((cid, content_obj))

    objects = sorted(objects, key=lambda x: x[0])

    pdf = bytearray()
    pdf.extend(b"%PDF-1.4\n")

    offsets = [0]
    for obj_id, obj_data in objects:
        offsets.append(len(pdf))
        pdf.extend(f"{obj_id} 0 obj\n".encode("ascii"))
        pdf.extend(obj_data.encode("latin-1"))
        pdf.extend(b"\nendobj\n")

    xref_pos = len(pdf)
    total = max(obj_id for obj_id, _ in objects) + 1
    pdf.extend(f"xref\n0 {total}\n".encode("ascii"))
    pdf.extend(b"0000000000 65535 f \n")
    for i in range(1, total):
        off = offsets[i] if i < len(offsets) else 0
        pdf.extend(f"{off:010d} 00000 n \n".encode("ascii"))

    pdf.extend(
        (
            "trailer\n"
            f"<< /Size {total} /Root 1 0 R >>\n"
            "startxref\n"
            f"{xref_pos}\n"
            "%%EOF\n"
        ).encode("ascii")
    )

    with open(output_path, "wb") as f:
        f.write(pdf)


def main():
    if len(sys.argv) != 3:
        print("Usage: python tools/generate_instructions_pdf.py <input.md> <output.pdf>")
        raise SystemExit(1)

    input_path = sys.argv[1]
    output_path = sys.argv[2]

    with open(input_path, "r", encoding="utf-8") as f:
        md = f.read()

    lines = _render_markdown_as_plain(md)
    build_simple_pdf(lines, output_path)
    print(f"Generated PDF: {output_path}")


if __name__ == "__main__":
    main()
