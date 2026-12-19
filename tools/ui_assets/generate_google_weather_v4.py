#!/usr/bin/env python3
"""Prepara os SVGs V4 de docs/google-weather-v4 para o TFT."""

import argparse
import ctypes as c
from collections import Counter
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET

WIDTH, HEIGHT, ICON_SIZE, SCALE = 48, 42, 42, 3
SVG = "{http://www.w3.org/2000/svg}"
PAINTS = ("fill", "stroke")
# Ordem dos elementos visíveis no SVG. Paths dentro de máscaras ficam intactos.
ROLES = {
    "blizzard": "fixed snow",
    "clear_night": "moon",
    "cloudy": "cloud cloud cloud",
    "drizzle": "cloud cloud cloud rain",
    "flurries": "cloud cloud cloud snow",
    "haze_fog": "fixed",
    "heavy_rain": "cloud rain",
    "heavy_snow": "cloud snow snow snow snow snow",
    "hurricane": "fixed fixed fixed fixed",
    "icy": "cloud ice",
    "mostly_clear_night": "moon cloud",
    "mostly_cloudy_day": "sun cloud",
    "mostly_cloudy_night": "moon cloud",
    "mostly_sunny": "sun cloud",
    "partly_cloudy": "sun cloud",
    "partly_cloudy_night": "moon cloud",
    "rain_showers": "cloud rain",
    "sleet_hail": "cloud ice ice",
    "strong_thunderstorms": "lightning lightning cloud lightning",
    "sunny": "sun",
    "thunderstorms_day": "sun cloud rain lightning",
    "thunderstorms": "cloud rain lightning",
    "thunderstorms_night": "moon cloud rain lightning",
    "tornado": "fixed fixed fixed fixed fixed",
    "windy": "fixed fixed",
}
ROLE_INDEX = {name: i for i, name in enumerate("fixed sun moon cloud rain snow lightning ice".split())}


class Rect(c.Structure):
    _fields_ = [(name, c.c_double) for name in ("x", "y", "width", "height")]


def bind(lib, name, result, *args):
    fn = getattr(lib, name)
    fn.restype, fn.argtypes = result, args
    return fn


class Rasterizer:
    def __init__(self, width=WIDTH, height=HEIGHT, icon_size=ICON_SIZE):
        self.width, self.height, self.icon_size = width, height, icon_size
        svg = c.CDLL("librsvg-2.so.2")
        cairo = c.CDLL("libcairo.so.2")
        gobject = c.CDLL("libgobject-2.0.so.0")
        ptr, integer = c.c_void_p, c.c_int
        self.load = bind(svg, "rsvg_handle_new_from_data", ptr, c.c_char_p, c.c_size_t, ptr)
        self.render = bind(svg, "rsvg_handle_render_document", integer, ptr, ptr, c.POINTER(Rect), ptr)
        self.surface = bind(cairo, "cairo_image_surface_create", ptr, integer, integer, integer)
        self.context = bind(cairo, "cairo_create", ptr, ptr)
        self.flush = bind(cairo, "cairo_surface_flush", None, ptr)
        self.data = bind(cairo, "cairo_image_surface_get_data", ptr, ptr)
        self.free_context = bind(cairo, "cairo_destroy", None, ptr)
        self.free_surface = bind(cairo, "cairo_surface_destroy", None, ptr)
        self.unref = bind(gobject, "g_object_unref", None, ptr)

    def __call__(self, svg):
        width, height = self.width * SCALE, self.height * SCALE
        viewport = Rect((self.width - self.icon_size) * SCALE / 2,
                        (self.height - self.icon_size) * SCALE / 2,
                        self.icon_size * SCALE, self.icon_size * SCALE)
        handle = self.load(svg, len(svg), None)
        if not handle:
            raise ValueError("SVG inválido")
        surface = self.surface(0, width, height)  # CAIRO_FORMAT_ARGB32
        context = self.context(surface)
        try:
            if not self.render(handle, context, c.byref(viewport), None):
                raise ValueError("Falha ao rasterizar o SVG")
            self.flush(surface)
            argb = c.string_at(self.data(surface), width * height * 4)
        finally:
            self.free_context(context)
            self.free_surface(surface)
            self.unref(handle)
        order = (3, 2, 1, 0) if sys.byteorder == "little" else (0, 1, 2, 3)
        count = SCALE * SCALE
        return [
            tuple((sum(argb[((y * SCALE + row) * width + x * SCALE + col) * 4 + channel]
                       for row in range(SCALE) for col in range(SCALE)) + count // 2) // count
                  for channel in order)
            for y in range(self.height) for x in range(self.width)
        ]


def shapes(element):
    for child in element:
        name = child.tag.removeprefix(SVG)
        if name in ("defs", "mask"):
            continue
        if name in ("path", "rect", "circle", "ellipse", "line", "polygon", "polyline"):
            yield child
        else:
            yield from shapes(child)


def painted(svg, roles, target, white):
    root = ET.fromstring(svg)
    elements = tuple(shapes(root))
    if len(elements) != len(roles):
        raise ValueError("Mudou a ordem de pintura do SVG; reveja ROLES")
    gradients = {node.get("id"): node for node in root.iter()
                 if node.tag in (SVG + "linearGradient", SVG + "radialGradient")}
    replacements = {}
    defs = ET.SubElement(root, SVG + "defs")
    for node, role in zip(elements, roles):
        if not white and role == target:
            continue
        rgb = "#fff" if white and role == target else "#000"
        for attr in PAINTS:
            value = node.get(attr, "black" if attr == "fill" else "none")
            if value == "none":
                continue
            match = re.fullmatch(r"url\(#([\w-]+)\)", value)
            if match:
                identifier = match[1]
                key = identifier, rgb
                if key not in replacements:
                    gradient = ET.fromstring(ET.tostring(gradients[identifier]))
                    alias = f"palette_{len(replacements)}"
                    gradient.set("id", alias)
                    for stop in gradient:
                        stop.set("stop-color", rgb)
                    defs.append(gradient)
                    replacements[key] = alias
                node.set(attr, f"url(#{replacements[key]})")
            else:
                node.set(attr, rgb)
    return ET.tostring(root)


def encode(svg, roles, rasterize):
    root = ET.fromstring(svg)
    if root.get("viewBox") != "0 0 48 48" or len(tuple(shapes(root))) != len(roles):
        raise ValueError("Geometria ou ordem inesperada no SVG")
    original = rasterize(svg)
    unique = sorted(set(roles), key=ROLE_INDEX.__getitem__)
    masks = {role: rasterize(painted(svg, roles, role, True)) for role in unique} if len(unique) > 1 else {}
    layers = {role: rasterize(painted(svg, roles, role, False)) for role in unique} if masks else {}
    payload = bytearray()
    width, height = rasterize.width, rasterize.height
    for y in range(height):
        row = original[y * width:(y + 1) * width]
        visible = [i for i, pixel in enumerate(row) if pixel[0]]
        if not visible:
            payload.extend((0, 0))
            continue
        first, last = visible[0], visible[-1]
        payload.extend((first, last - first + 1))
        for x in range(first, last + 1):
            i = y * width + x
            alpha, *rgb = original[i]
            payload.append(alpha)
            if not alpha:
                continue
            active = [role for role in unique if not masks or masks[role][i][1]]
            if not active:
                active = [unique[0]]
            payload.extend((*rgb, sum(1 << ROLE_INDEX[role] for role in active)))
            pending = [alpha, *rgb]
            for role in active[:-1]:
                part = [masks[role][i][1], *layers[role][i][1:]]
                contribution = [min(a, b) for a, b in zip(part, pending)]
                payload.extend(contribution)
                pending = [a - b for a, b in zip(pending, contribution)]
    return payload


def compactar(data, height=HEIGHT):
    """Dicionário local sem perdas, com escape 255 para registros literais."""
    rows = []
    cursor = 0
    counts = Counter()
    for _ in range(height):
        limits = data[cursor:cursor + 2]
        cursor += 2
        pixels = []
        for _ in range(limits[1]):
            start = cursor
            cursor += 1
            if data[start]:
                cursor += 4 + 4 * (data[start + 4].bit_count() - 1)
            record = bytes(data[start:cursor])
            pixels.append(record)
            counts[record] += 1
        rows.append((limits, pixels))
    if cursor != len(data):
        raise ValueError("Tamanho inválido nos registros do ícone")

    def savings(record):
        return len(record) * (counts[record] - 1) - 2

    records = [rec for rec in sorted(counts, key=savings, reverse=True) if savings(rec) > 0][:255]
    indices = {record: i for i, record in enumerate(records)}
    offsets = bytearray()
    values = bytearray()
    for record in records:
        offsets.extend((2 * len(records) + len(values)).to_bytes(2, "little"))
        values.extend(record)
    output = bytearray((len(offsets) + len(values)).to_bytes(2, "little"))
    output.extend(offsets)
    output.extend(values)
    row_offsets = bytearray()
    row_data = bytearray()
    for limits, pixels in rows:
        row_offsets.extend(len(row_data).to_bytes(2, "little"))
        row_data.extend(limits)
        for record in pixels:
            index = indices.get(record, 255)
            row_data.append(index)
            if index == 255:
                row_data.extend(record)
    return output + row_offsets + row_data


def main():
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, default=root / "docs/google-weather-v4")
    parser.add_argument("--output", type=Path, default=root / "src/render/google_weather_v4_assets.inc")
    args = parser.parse_args()
    if {p.name for p in args.source.glob("*.svg")} != {f"{name}_light.svg" for name in ROLES}:
        parser.error("A origem deve conter exatamente os 25 SVGs previstos")
    rasterize = Rasterizer()
    output = ["// Gerado por tools/ui_assets/generate_google_weather_v4.py.\n"]
    size = 0
    for name, roles in ROLES.items():
        svg = (args.source / f"{name}_light.svg").read_bytes()
        data = compactar(encode(svg, roles.split(), rasterize))
        size += len(data)
        output.append(f"const uint8_t v4_{name}[] PROGMEM = {{\n")
        output.extend("    " + ", ".join(map(str, data[i:i + 24])) + ",\n"
                      for i in range(0, len(data), 24))
        output.append("};\n")
    output.append("constexpr const uint8_t* ICONES_V4[] = {\n")
    output.extend(f"    v4_{name},\n" for name in ROLES)
    output.append("};\n")
    output.append("constexpr const char* NOMES_V4[] = {\n")
    output.extend(f'    "{name}",\n' for name in ROLES)
    output.append("};\n")
    args.output.write_text("".join(output), encoding="utf-8")
    print(f"{len(ROLES)} ícones, {size} bytes de dados")


if __name__ == "__main__":
    main()
