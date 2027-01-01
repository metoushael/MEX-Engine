#!/usr/bin/env python3
"""Dessine les ressources d'interface de City Bay (bouton, icône) avec PIL.
Générateur d'images AI peu fiable pour les ressources UI : on préfère un tracé
propre, déterministe et sans artefact."""
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

IMAGES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "actifs", "image")


def vertical_gradient(w, h, haut, bas):
    """Image dégradée du haut vers le bas."""
    im = Image.new("RGB", (w, h))
    px = im.load()
    for y in range(h):
        t = y / max(1, h - 1)
        col = tuple(int(haut[i] + (bas[i] - haut[i]) * t) for i in range(3))
        for x in range(w):
            px[x, y] = col
    return im


def bouton(chemin):
    """Bouton de menu : rectangle arrondi sombre, bord néon cyan, surcharge claire."""
    w, h = 1024, 512
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # Fond dégradé du bouton, découpé en rectangle arrondi.
    grad = vertical_gradient(w, h, (38, 40, 66), (14, 14, 26)).convert("RGBA")
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).rounded_rectangle([4, 4, w - 4, h - 4], radius=90, fill=255)
    im.paste(grad, (0, 0), mask)
    # Bord néon.
    d.rounded_rectangle([4, 4, w - 4, h - 4], radius=90, outline=(90, 230, 255, 255), width=8)
    d.rounded_rectangle([16, 16, w - 16, h - 16], radius=74, outline=(255, 90, 200, 120), width=3)
    # Surcharge claire en haut.
    clair = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    dc = ImageDraw.Draw(clair)
    dc.rounded_rectangle([10, 10, w - 10, h * 0.46], radius=84, fill=(255, 255, 255, 26))
    im = Image.alpha_composite(im, clair)
    # Éclat néon sur le bord supérieur.
    glow = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    dg = ImageDraw.Draw(glow)
    dg.ellipse([w * 0.15, -h * 0.4, w * 0.85, h * 0.25], fill=(90, 230, 255, 90))
    glow = glow.filter(ImageFilter.GaussianBlur(40))
    im = Image.alpha_composite(im, glow)
    im.convert("RGB").save(chemin)
    print("bouton :", chemin)


def icone(chemin, police):
    """Icône de l'application : fond nuit, cercle néon, palmier, mention."""
    w = h = 1024
    im = vertical_gradient(w, h, (16, 12, 44), (6, 6, 20)).convert("RGBA")
    d = ImageDraw.Draw(im)
    # Lune / cercle néon.
    d.ellipse([w * 0.16, h * 0.14, w * 0.84, h * 0.86], outline=(90, 230, 255, 255), width=10)
    d.ellipse([w * 0.24, h * 0.22, w * 0.76, h * 0.78], outline=(255, 90, 200, 200), width=5)
    # Palmier stylisé.
    tx, ty = w * 0.5, h * 0.72
    d.line([tx, ty, tx, ty - h * 0.26], fill=(240, 240, 255, 255), width=14)
    for angle in (-2.4, -1.7, -1.0, -0.35, 0.35, 1.0, 1.7, 2.4):
        import math
        lx = tx + math.sin(angle) * h * 0.16
        ly = ty - h * 0.26 + math.cos(angle) * h * 0.05
        d.line([tx, ty - h * 0.26, lx, ly], fill=(80, 220, 160, 255), width=16)
    # Mention.
    try:
        f = ImageFont.truetype(police, 62)
        texte = "CITY BAY"
        tw = d.textlength(texte, font=f)
        d.text(((w - tw) / 2, h * 0.88), texte, font=f, fill=(255, 240, 200, 255))
    except Exception as exc:  # police absente : on garde le cercle seul
        print("icône : police indisponible (%s)" % exc)
    im.convert("RGB").save(chemin)
    print("icône :", chemin)


if __name__ == "__main__":
    os.makedirs(IMAGES, exist_ok=True)
    bouton(os.path.join(IMAGES, "bouton.png"))
    icone(os.path.join(IMAGES, "icone.png"),
          os.path.join(IMAGES, "..", "fonts", "Rajdhani-Bold.ttf"))
