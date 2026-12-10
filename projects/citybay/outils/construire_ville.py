#!/usr/bin/env python3
# Neon Bay : construit la ville hors ligne.
#
#   python3 outils/construire_ville.py <dossier des kits Kenney> [dossier de sortie]
#
# Lit les modèles des kits Kenney (CC0), dessine les rues, pose les immeubles, et écrit :
#   ville/atlas.png        une seule image de couleurs pour toute la ville
#   ville/morceau_NN.glb   la ville découpée en morceaux (un maillage par morceau)
#   ville/ville.json       boîtes de collision, rues, lieux des missions
# Le jeu charge ces fichiers tels quels : il n'y a rien à calculer au lancement.
import json, math, os, random, struct, sys
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb import Glb

KITS = sys.argv[1] if len(sys.argv) > 1 else '/home/user/.cache/actifs'
SORTIE = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'ville')
os.makedirs(SORTIE, exist_ok=True)
random.seed(2026)

# ---------------------------------------------------------------- plan de la ville
PAS = 52.0                                  # d'une rue à la suivante
XS = [-208.0 + PAS * i for i in range(9)]   # rues nord-sud
ZS = [-130.0 + PAS * j for j in range(6)]   # rues est-ouest (la dernière : Ocean Drive)
DEMI_RUE = 5.0
TROTTOIR = 3.0
DEMI_BLOC = PAS / 2 - DEMI_RUE              # 21 : bloc avec son trottoir
DEMI_INT = DEMI_BLOC - TROTTOIR             # 18 : intérieur du bloc
Y_TROTTOIR = 0.06
NB_BX, NB_BZ = 8, 5

PLAN = [
    ['DOCK', 'DOCK', 'IND', 'COM', 'COM', 'SUB', 'SUB', 'SUB'],
    ['ARENE', 'IND', 'DEPOT', 'COM', 'DT', 'COM', 'SUB', 'SUB'],
    ['IND', 'COM', 'DT', 'DT', 'DT', 'POLICE', 'COM', 'SUB'],
    ['COM', 'COM', 'DT', 'PARC', 'DT', 'COM', 'COM', 'MAISON'],
    ['HOTEL', 'HOTEL', 'MOTEL', 'PLACE', 'HOTEL', 'HOTEL', 'PARC', 'HOTEL'],
]

def centre_bloc(bx, bz):
    return XS[bx] + PAS / 2, ZS[bz] + PAS / 2

# ---------------------------------------------------------------- atlas
CASE = 512
ATLAS_L, ATLAS_H = 4 * CASE, 2 * CASE
atlas = Image.new('RGBA', (ATLAS_L, ATLAS_H), (0, 0, 0, 255))
CASES = {}   # nom du kit -> (colonne, ligne)

def teinter(im, teinte):
    """Murs clairs et peu saturés repeints dans une couleur pastel (façades Art déco)."""
    a = np.array(im.convert('RGB')).astype(np.float32) / 255.0
    mx = a.max(2); mn = a.min(2)
    sat = (mx - mn) / np.maximum(mx, 1e-3)
    clair = (sat < 0.22) & (mx > 0.5)
    t = np.array(teinte, dtype=np.float32)
    a[clair] = a[clair] * t
    return Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).convert('RGBA')

def charger_case(nom, dossier, col, lig, teinte=None):
    im = Image.open(os.path.join(KITS, dossier, 'Models', 'GLB format', 'Textures', 'colormap.png')).convert('RGBA')
    if teinte:
        im = teinter(im, teinte)
    atlas.paste(im, (col * CASE, lig * CASE))
    CASES[nom] = (col, lig)

charger_case('com', 'city-kit-commercial', 0, 0)
charger_case('com_rose', 'city-kit-commercial', 1, 0, (1.0, 0.72, 0.80))
charger_case('com_turq', 'city-kit-commercial', 2, 0, (0.62, 0.95, 0.90))
charger_case('sub', 'city-kit-suburban', 3, 0)
charger_case('ind', 'city-kit-industrial', 0, 1)
charger_case('rue', 'city-kit-roads', 1, 1)
charger_case('auto', 'car-kit', 2, 1)
CASES['palette'] = (3, 1)

PALETTE = {}
PAL_PX = 32

def couleur(rgb):
    """Coordonnées UV d'une couleur unie (ajoutée à la palette au besoin)."""
    cle = tuple(int(round(max(0.0, min(1.0, c)) * 255)) for c in rgb[:3])
    if cle not in PALETTE:
        n = len(PALETTE)
        assert n < (CASE // PAL_PX) ** 2, 'palette pleine'
        px = CASES['palette'][0] * CASE + (n % (CASE // PAL_PX)) * PAL_PX
        py = CASES['palette'][1] * CASE + (n // (CASE // PAL_PX)) * PAL_PX
        atlas.paste(Image.new('RGBA', (PAL_PX, PAL_PX), cle + (255,)), (px, py))
        PALETTE[cle] = ((px + PAL_PX / 2) / ATLAS_L, (py + PAL_PX / 2) / ATLAS_H)
    return PALETTE[cle]

C = {
    'asphalte': (0.20, 0.20, 0.23), 'asphalte2': (0.25, 0.25, 0.28), 'jaune': (0.95, 0.75, 0.15),
    'blanc': (0.92, 0.92, 0.90), 'trottoir': (0.72, 0.70, 0.68), 'bordure': (0.55, 0.54, 0.53),
    'dalle': (0.80, 0.76, 0.70), 'herbe': (0.36, 0.62, 0.30), 'herbe2': (0.30, 0.55, 0.28),
    'sable': (0.93, 0.84, 0.62), 'sable2': (0.86, 0.76, 0.54), 'promenade': (0.95, 0.70, 0.66),
    'beton': (0.62, 0.62, 0.64), 'beton_sombre': (0.42, 0.42, 0.45), 'rouge': (0.85, 0.20, 0.22),
    'rose': (1.0, 0.35, 0.65), 'turquoise': (0.15, 0.85, 0.80), 'bleu_nuit': (0.10, 0.12, 0.25),
    'parking': (0.30, 0.30, 0.33), 'terre': (0.55, 0.42, 0.30), 'ring': (0.75, 0.25, 0.22),
    'ile': (0.45, 0.50, 0.42),
}

# ---------------------------------------------------------------- maillage en morceaux
TAILLE_MORCEAU = 2 * PAS

class Morceau:
    def __init__(self):
        self.pos = []; self.nor = []; self.uv = []; self.idx = []; self.n = 0

    def ajouter(self, pos, nor, uv, idx):
        self.pos.append(np.asarray(pos, dtype=np.float32))
        self.nor.append(np.asarray(nor, dtype=np.float32))
        self.uv.append(np.asarray(uv, dtype=np.float32))
        self.idx.append(np.asarray(idx, dtype=np.uint32) + self.n)
        self.n += len(pos)

morceaux = {}

def morceau_pour(x, z, loin=False):
    if loin:
        cle = ('loin', 0)
    else:
        cle = (int(math.floor((x - XS[0] + DEMI_RUE) / TAILLE_MORCEAU)), int(math.floor((z - ZS[0] + DEMI_RUE) / TAILLE_MORCEAU)))
        cle = (max(0, min(3, cle[0])), max(0, min(2, cle[1])))
    if cle not in morceaux:
        morceaux[cle] = Morceau()
    return morceaux[cle]

def quad(a, b, c, d, rgb, loin=False):
    """Quadrilatère a-b-c-d ; la face visible est celle où les points tournent à gauche."""
    p = np.array([a, b, c, d], dtype=np.float64)
    n = np.cross(p[1] - p[0], p[2] - p[0])
    n = n / max(np.linalg.norm(n), 1e-9)
    uv = couleur(rgb)
    m = morceau_pour(p[:, 0].mean(), p[:, 2].mean(), loin)
    m.ajouter(p, [n] * 4, [uv] * 4, [0, 1, 2, 0, 2, 3])

def sol(x0, x1, z0, z1, y, rgb, loin=False):
    """Rectangle horizontal tourné vers le haut, découpé pour rester dans son morceau."""
    if x1 - x0 > 60 and not loin:
        xm = (x0 + x1) / 2
        sol(x0, xm, z0, z1, y, rgb); sol(xm, x1, z0, z1, y, rgb); return
    if z1 - z0 > 60 and not loin:
        zm = (z0 + z1) / 2
        sol(x0, x1, z0, zm, y, rgb); sol(x0, x1, zm, z1, y, rgb); return
    quad((x0, y, z0), (x0, y, z1), (x1, y, z1), (x1, y, z0), rgb, loin)

def boite(x0, x1, y0, y1, z0, z1, rgb, dessus=None, loin=False):
    """Boîte sans fond ; « dessus » donne une autre couleur à la face du haut."""
    quad((x0, y1, z0), (x0, y1, z1), (x1, y1, z1), (x1, y1, z0), dessus or rgb, loin)
    quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), rgb, loin)   # +Z
    quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), rgb, loin)   # -Z
    quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), rgb, loin)   # +X
    quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), rgb, loin)   # -X

# ---------------------------------------------------------------- modèles des kits
DOSSIERS = {
    'com': 'city-kit-commercial/Models/GLB format', 'sub': 'city-kit-suburban/Models/GLB format',
    'ind': 'city-kit-industrial/Models/GLB format', 'rue': 'city-kit-roads/Models/GLB format',
    'auto': 'car-kit/Models/GLB format', 'nat': 'nature-kit/Models/GLTF format',
}
_modeles = {}

def modele(kit, nom):
    cle = (kit, nom)
    if cle not in _modeles:
        g = Glb(os.path.join(KITS, DOSSIERS[kit], nom + '.glb'))
        prims = []
        for pos, nor, uv, idx, mat in g.primitives():
            if nor is None:
                nor = np.tile([0.0, 1.0, 0.0], (len(pos), 1))
            pbr = mat.get('pbrMetallicRoughness', {})
            plat = None
            if uv is None or 'baseColorTexture' not in pbr:
                plat = pbr.get('baseColorFactor', [0.8, 0.8, 0.8, 1])[:3]
            # Soude les sommets identiques (les kits répètent chaque sommet par triangle).
            lignes = np.hstack([pos, nor, uv if uv is not None else np.zeros((len(pos), 2))]).round(5)
            _, premier, inverse = np.unique(lignes, axis=0, return_index=True, return_inverse=True)
            inverse = inverse.reshape(-1)
            pos = pos[premier]; nor = nor[premier]
            if uv is not None:
                uv = uv[premier]
            idx = inverse[idx]
            prims.append((pos, nor, uv, idx, plat))
        tout = np.vstack([p[0] for p in prims])
        _modeles[cle] = (prims, tout.min(0), tout.max(0))
    return _modeles[cle]

collisions = []   # [cx, cz, demi_x, demi_z, hauteur]
compte = {'sommets': 0, 'modeles': 0}

def poser(kit, nom, x, z, angle=0, echelle=1.0, ey=None, y=0.0, case=None, collision=True, marge=0.97, loin=False, centre=True):
    """Pose un modèle ; « angle » en degrés autour de Y (0 : la façade regarde +Z).
    Avec « centre », le milieu de son emprise au sol est placé en (x, z)."""
    prims, mn, mx = modele(kit, nom)
    a = math.radians(angle)
    ca, sa = math.cos(a), math.sin(a)
    R = np.array([[ca, 0, sa], [0, 1, 0], [-sa, 0, ca]])
    S = np.array([echelle, ey if ey else echelle, echelle])
    M = R * S
    c = (mn + mx) / 2 if centre else np.zeros(3)
    t = np.array([x, y, z]) - M @ np.array([c[0], 0, c[2]])
    col_case = CASES[case or kit] if (case or kit) in CASES else None
    m = morceau_pour(x, z, loin)
    lo = np.array([1e9] * 3); hi = np.array([-1e9] * 3)
    for pos, nor, uv, idx, plat in prims:
        P = pos @ M.T + t
        N = nor @ R.T
        if plat is not None:
            u0 = couleur(plat)
            UV = np.tile(u0, (len(P), 1))
        else:
            UV = np.empty((len(P), 2))
            UV[:, 0] = (col_case[0] + np.clip(uv[:, 0], 0.002, 0.998)) / 4.0
            UV[:, 1] = (col_case[1] + np.clip(uv[:, 1], 0.002, 0.998)) / 2.0
        m.ajouter(P, N, UV, idx)
        lo = np.minimum(lo, P.min(0)); hi = np.maximum(hi, P.max(0))
        compte['sommets'] += len(P)
    compte['modeles'] += 1
    if collision:
        collisions.append([round((lo[0] + hi[0]) / 2, 2), round((lo[2] + hi[2]) / 2, 2),
                           round((hi[0] - lo[0]) / 2 * marge, 2), round((hi[2] - lo[2]) / 2 * marge, 2), round(hi[1], 1)])
    return lo, hi

def collision(cx, cz, dx, dz, h):
    collisions.append([round(cx, 2), round(cz, 2), round(dx, 2), round(dz, 2), round(h, 1)])

def largeur(kit, nom):
    _, mn, mx = modele(kit, nom)
    return mx[0] - mn[0], mx[2] - mn[2]

lieux = {}        # nom -> [x, z, cap en degrés]
neons = []        # [x, y, z, demi_x, demi_y, demi_z, couleur 0..3]
garees = []       # voitures garées (déjà dans le maillage) : pour information

def lieu(nom, x, z, cap=0.0):
    lieux[nom] = [round(float(x), 2), round(float(z), 2), cap]

# ---------------------------------------------------------------- rues
def rues():
    # Carrefours : asphalte uni.
    for x in XS:
        for z in ZS:
            sol(x - DEMI_RUE, x + DEMI_RUE, z - DEMI_RUE, z + DEMI_RUE, 0.0, C['asphalte2'])
    # Tronçons : passages piétons aux deux bouts, double ligne jaune au milieu.
    def troncon(x0, x1, z0, z1, le_long_de_x):
        if le_long_de_x:
            u0, u1, v0, v1 = x0, x1, z0, z1
            def r(ua, ub, va, vb, rgb): sol(ua, ub, va, vb, 0.0, rgb)
        else:
            u0, u1, v0, v1 = z0, z1, x0, x1
            def r(ua, ub, va, vb, rgb): sol(va, vb, ua, ub, 0.0, rgb)
        pp = 3.0      # profondeur du passage piétons
        # passages : bandes blanches et asphalte alternées dans la largeur
        for (a, b) in ((u0 + 1.0, u0 + 1.0 + pp), (u1 - 1.0 - pp, u1 - 1.0)):
            v = v0; k = 0
            while v < v1 - 1e-6:
                w = 0.5 if k % 2 == 0 else 0.75
                w = min(w, v1 - v)
                r(a, b, v, v + w, C['asphalte'] if k % 2 == 0 else C['blanc'])
                v += w; k += 1
        r(u0, u0 + 1.0, v0, v1, C['asphalte'])
        r(u1 - 1.0, u1, v0, v1, C['asphalte'])
        # ligne d'arrêt puis voies
        a, b = u0 + 1.0 + pp, u1 - 1.0 - pp
        vm = (v0 + v1) / 2
        r(a, a + 0.8, v0, v1, C['asphalte']); r(b - 0.8, b, v0, v1, C['asphalte'])
        r(a + 0.8, a + 1.2, v0, vm, C['asphalte']); r(a + 0.8, a + 1.2, vm, v1, C['blanc'])
        r(b - 1.2, b - 0.8, v0, vm, C['blanc']); r(b - 1.2, b - 0.8, vm, v1, C['asphalte'])
        a += 1.2; b -= 1.2
        r(a, b, v0, vm - 0.30, C['asphalte'])
        r(a, b, vm - 0.30, vm - 0.14, C['jaune'])
        r(a, b, vm - 0.14, vm + 0.14, C['asphalte'])
        r(a, b, vm + 0.14, vm + 0.30, C['jaune'])
        r(a, b, vm + 0.30, v1, C['asphalte'])
    for j, z in enumerate(ZS):
        for i in range(len(XS) - 1):
            troncon(XS[i] + DEMI_RUE, XS[i + 1] - DEMI_RUE, z - DEMI_RUE, z + DEMI_RUE, True)
    for i, x in enumerate(XS):
        for j in range(len(ZS) - 1):
            troncon(x - DEMI_RUE, x + DEMI_RUE, ZS[j] + DEMI_RUE, ZS[j + 1] - DEMI_RUE, False)

def socle(bx, bz, rgb_interieur):
    """Trottoir en anneau autour du bloc, bordure, et sol intérieur."""
    cx, cz = centre_bloc(bx, bz)
    d, i = DEMI_BLOC, DEMI_INT
    y = Y_TROTTOIR
    sol(cx - d, cx + d, cz - d, cz - i, y, C['trottoir'])
    sol(cx - d, cx + d, cz + i, cz + d, y, C['trottoir'])
    sol(cx - d, cx - i, cz - i, cz + i, y, C['trottoir'])
    sol(cx + i, cx + d, cz - i, cz + i, y, C['trottoir'])
    sol(cx - i, cx + i, cz - i, cz + i, y, rgb_interieur)
    quad((cx - d, 0, cz + d), (cx + d, 0, cz + d), (cx + d, y, cz + d), (cx - d, y, cz + d), C['bordure'])
    quad((cx + d, 0, cz - d), (cx - d, 0, cz - d), (cx - d, y, cz - d), (cx + d, y, cz - d), C['bordure'])
    quad((cx + d, 0, cz + d), (cx + d, 0, cz - d), (cx + d, y, cz - d), (cx + d, y, cz + d), C['bordure'])
    quad((cx - d, 0, cz - d), (cx - d, 0, cz + d), (cx - d, y, cz + d), (cx - d, y, cz - d), C['bordure'])

def lampadaires(bx, bz):
    cx, cz = centre_bloc(bx, bz)
    e = DEMI_BLOC - 0.8
    # Le bras du lampadaire part vers -Z : on le tourne vers la rue.
    poser('rue', 'light-square', cx - 10, cz + e, 180, 11, collision=False, centre=False)
    poser('rue', 'light-square', cx + 10, cz - e, 0, 11, collision=False, centre=False)
    poser('rue', 'light-square', cx + e, cz + 10, -90, 11, collision=False, centre=False)
    poser('rue', 'light-square', cx - e, cz - 10, 90, 11, collision=False, centre=False)

PALMIERS = ['tree_palmTall', 'tree_palmDetailedTall', 'tree_palm', 'tree_palmBend']

def palmier(x, z, grand=True, col=True):
    nom = random.choice(PALMIERS if grand else ['tree_palmShort', 'tree_palmDetailedShort'])
    poser('nat', nom, x, z, random.uniform(0, 360), random.uniform(6.0, 7.2), collision=False, centre=False)
    if col:
        collision(x, z, 0.35, 0.35, 6.0)

# ---------------------------------------------------------------- blocs
PETITS = ['building-a', 'building-b', 'building-c', 'building-d', 'building-h', 'building-f', 'building-g']
LARGES = ['building-e', 'building-k']
TOURS = ['building-skyscraper-a', 'building-skyscraper-b', 'building-skyscraper-c', 'building-skyscraper-d', 'building-skyscraper-e', 'building-m', 'building-l']
MAISONS = ['building-type-a', 'building-type-c', 'building-type-e', 'building-type-g', 'building-type-h', 'building-type-f', 'building-type-b', 'building-type-d']
USINES = ['building-g', 'building-k', 'building-p', 'building-s', 'building-t', 'building-m', 'building-a']

def facade(kit, nom, cx, cz, cote, decalage, largeur_voulue, case=None, ey=None, retrait=1.2):
    """Pose un bâtiment contre un côté du bloc ('N', 'S', 'E', 'O'), façade vers la rue."""
    lx, lz = largeur(kit, nom)
    e = largeur_voulue / lx
    prof = lz * e
    r = DEMI_INT - retrait - prof / 2
    if cote == 'S':
        return poser(kit, nom, cx + decalage, cz + r, 0, e, ey=(ey * e if ey else None), case=case)
    if cote == 'N':
        return poser(kit, nom, cx + decalage, cz - r, 180, e, ey=(ey * e if ey else None), case=case)
    if cote == 'E':
        return poser(kit, nom, cx + r, cz + decalage, 90, e, ey=(ey * e if ey else None), case=case)
    return poser(kit, nom, cx - r, cz + decalage, -90, e, ey=(ey * e if ey else None), case=case)

def neon_sur(lo, hi, cote, teinte):
    """Bandeau lumineux en haut d'une façade."""
    y = hi[1] - 0.6
    if cote == 'S':
        neons.append([(lo[0] + hi[0]) / 2, y, hi[2] + 0.12, (hi[0] - lo[0]) / 2 * 0.9, 0.22, 0.12, teinte])
    elif cote == 'N':
        neons.append([(lo[0] + hi[0]) / 2, y, lo[2] - 0.12, (hi[0] - lo[0]) / 2 * 0.9, 0.22, 0.12, teinte])
    elif cote == 'E':
        neons.append([hi[0] + 0.12, y, (lo[2] + hi[2]) / 2, 0.12, 0.22, (hi[2] - lo[2]) / 2 * 0.9, teinte])
    else:
        neons.append([lo[0] - 0.12, y, (lo[2] + hi[2]) / 2, 0.12, 0.22, (hi[2] - lo[2]) / 2 * 0.9, teinte])

def bloc_com(bx, bz, hotel=False):
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['dalle'] if hotel else C['beton'])
    cases = ['com_rose', 'com_turq', 'com'] if hotel else ['com', 'com', 'com', 'com_rose', 'com_turq']
    for cote in ('N', 'S'):
        if random.random() < (0.7 if hotel else 0.35):
            # deux immeubles larges
            for k, dec in enumerate((-8.8, 8.8)):
                nom = random.choice(PETITS + LARGES)
                lo, hi = facade('com', nom, cx, cz, cote, dec, 15.5 if nom not in LARGES else 16.5, case=random.choice(cases), ey=random.choice([1.0, 1.25, 1.5]) if hotel else None)
                if hotel or random.random() < 0.4:
                    neon_sur(lo, hi, cote, random.randint(0, 3))
        else:
            for dec in (-11.8, 0.0, 11.8):
                nom = random.choice(PETITS)
                lo, hi = facade('com', nom, cx, cz, cote, dec, 11.2, case=random.choice(cases))
                if random.random() < 0.3:
                    neon_sur(lo, hi, cote, random.randint(0, 3))
    # ruelle : bennes
    for k in range(2):
        x = cx + random.uniform(-12, 12)
        poser('rue', 'dumpster', x, cz + random.uniform(-2, 2), random.choice([0, 90]), 7)
    lampadaires(bx, bz)

def bloc_dt(bx, bz):
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['dalle'])
    for sx in (-1, 1):
        for cote in ('N', 'S'):
            nom = random.choice(TOURS)
            lo, hi = facade('com', nom, cx, cz, cote, sx * 9.0, 15.8, case=random.choice(['com', 'com', 'com_turq']), ey=random.uniform(0.9, 1.35), retrait=0.8)
            if random.random() < 0.6:
                neon_sur(lo, hi, cote, random.randint(0, 3))
    lampadaires(bx, bz)

def bloc_sub(bx, bz, maison=False):
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['herbe'])
    k = 0
    for cote in ('N', 'S'):
        for sx in (-1, 1):
            nom = MAISONS[(bx * 3 + bz * 5 + k) % len(MAISONS)]; k += 1
            lo, hi = facade('sub', nom, cx, cz, cote, sx * 9.0, 13.0, retrait=3.0)
            # allée jusqu'au trottoir
            xm = (lo[0] + hi[0]) / 2
            if cote == 'S':
                sol(xm - 1.2, xm + 1.2, hi[2], cz + DEMI_INT, Y_TROTTOIR + 0.01, C['dalle'])
            else:
                sol(xm - 1.2, xm + 1.2, cz - DEMI_INT, lo[2], Y_TROTTOIR + 0.01, C['dalle'])
            if maison and cote == 'S' and sx == -1:
                lieu('maison', xm, cz + DEMI_INT + 1.0, 180.0)
    for (dx, dz) in ((-16, 0), (16, 0), (0, 0), (-5, 2), (6, -2)):
        nom = random.choice(['tree-large', 'tree-small'])
        poser('sub', nom, cx + dx, cz + dz + random.uniform(-1, 1), random.uniform(0, 360), 9.5, collision=False)
        collision(cx + dx, cz + dz, 0.4, 0.4, 5.0)
    lampadaires(bx, bz)

def bloc_ind(bx, bz):
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['parking'])
    noms = random.sample(USINES, 2)
    facade('ind', noms[0], cx, cz, 'N', -3.0 if random.random() < 0.5 else 3.0, 24.0, retrait=1.5)
    facade('ind', noms[1], cx, cz, 'S', 2.0, 22.0, retrait=1.5)
    poser('ind', 'detail-tank', cx + 13, cz + 0.5, 90, 7.5)
    poser('ind', 'chimney-large', cx - 13.5, cz + 0.5, 0, 4.5)
    for k in range(3):
        poser('ind', random.choice(['shipping-container-a', 'shipping-container-c']), cx - 4 + k * 3.4, cz + 1.0, 0, 7.0)
    lampadaires(bx, bz)

def conteneur(x, z, angle, y=0.0, col=True):
    return poser('ind', random.choice(['shipping-container-a', 'shipping-container-c', 'shipping-container-a']), x, z, angle, 7.0, y=y, collision=col)

def bloc_dock(bx, bz):
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['parking'])
    # rangées de conteneurs, parfois sur deux niveaux, avec des allées
    for rang in range(4):
        z = cz - 13.0 + rang * 8.6
        for k in range(5):
            x = cx - 13.5 + k * 6.6
            if (rang, k) in ((1, 2), (2, 2), (3, 4), (0, 0)):
                continue
            conteneur(x, z, 90)
            if random.random() < 0.45:
                conteneur(x, z, 90, y=2.45, col=False)
    poser('ind', 'water-tower', cx + 13.5, cz - 13.5, 0, 6.0)
    lampadaires(bx, bz)

def bloc_arene(bx, bz):
    """Cour fermée par des conteneurs, entrée à l'est ; au centre, le ring."""
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['parking'])
    L = 5.74 + 0.1   # longueur d'un conteneur
    demi = 15.0
    # murs nord et sud (conteneurs dans la longueur), mur ouest, mur est avec une porte
    for k in range(6):
        x = cx - demi + L / 2 + k * L - 2.2
        for z in (cz - demi, cz + demi):
            conteneur(x, z, 90)
            conteneur(x, z, 90, y=2.45, col=False)
    for k in range(5):
        z = cz - demi + 2.7 + L / 2 + k * L - 2.4
        conteneur(cx - demi - 1.0, z, 0)
        conteneur(cx - demi - 1.0, z, 0, y=2.45, col=False)
        if k != 2:
            conteneur(cx + demi + 1.0, z, 0)
            conteneur(cx + demi + 1.0, z, 0, y=2.45, col=False)
    # ring : disque peint et bordure de pneus (boîtes basses)
    n = 20
    r0, r1 = 7.5, 8.3
    for k in range(n):
        a0 = 2 * math.pi * k / n; a1 = 2 * math.pi * (k + 1) / n
        p = lambda r, a: (cx + r * math.cos(a), Y_TROTTOIR + 0.02, cz + r * math.sin(a))
        quad(p(r1, a0), p(r0, a0), p(r0, a1), p(r1, a1), C['blanc'])
        quad((cx, Y_TROTTOIR + 0.02, cz), p(r0, a1), p(r0, a0), (cx, Y_TROTTOIR + 0.02, cz), C['ring'])
    for (dx, dz) in ((-11, -11), (11, -11), (-11, 11), (11, 11)):
        poser('rue', 'construction-light', cx + dx, cz + dz, 0, 14, collision=False)
        collision(cx + dx, cz + dz, 0.3, 0.3, 3.0)
    lieu('arene', cx, cz, 0.0)
    lieu('arene_porte', cx + DEMI_BLOC + 1.5, cz, -90.0)
    lieu('arene_entree', cx + 11.0, cz, -90.0)
    neons.append([cx + demi + 1.0, 5.6, cz - 6.0, 0.15, 0.3, 2.6, 0])
    neons.append([cx + demi + 1.0, 5.6, cz + 6.0, 0.15, 0.3, 2.6, 0])

def voiture_garee(nom, x, z, angle):
    poser('auto', nom, x, z, angle, 1.4, marge=0.9)
    garees.append([nom, round(x, 2), round(z, 2), angle])

def bloc_depot(bx, bz):
    """Dépôt Flamingo Express : entrepôt au nord, parking au sud."""
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['parking'])
    lo, hi = facade('ind', 'building-r', cx, cz, 'N', 0.0, 30.0, retrait=1.0)
    neons.append([cx, hi[1] - 1.2, hi[2] + 0.15, 9.0, 0.5, 0.15, 0])
    # places de parking peintes
    for k in range(7):
        x = cx - 13.5 + k * 4.5
        sol(x - 0.08, x + 0.08, cz + 6.0, cz + 12.0, Y_TROTTOIR + 0.02, C['blanc'])
    voiture_garee('delivery', cx - 11.2, cz + 9.0, 180)
    voiture_garee('delivery-flat', cx - 6.7, cz + 9.0, 180)
    voiture_garee('truck', cx + 11.3, cz + 9.0, 180)
    lieu('depot_van', cx + 2.3, cz + 9.0, 0.0)          # la camionnette du joueur
    lieu('depot', cx + 2.3, cz + 2.5, 180.0)             # devant la porte : Sal
    lieu('depot_sal_auto', cx + 6.8, cz + 9.0, 0.0)      # la berline de Sal
    lieu('depot_sortie', cx, cz + DEMI_BLOC + DEMI_RUE - 2.5, 90.0)

def bloc_police(bx, bz):
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['dalle'])
    lo, hi = facade('com', 'building-n', cx, cz, 'N', 0.0, 28.0, retrait=1.0)
    neons.append([cx, hi[1] - 1.0, hi[2] + 0.15, 6.0, 0.4, 0.15, 3])
    for k in range(6):
        x = cx - 11.25 + k * 4.5
        sol(x - 0.08, x + 0.08, cz + 7.0, cz + 13.0, Y_TROTTOIR + 0.02, C['blanc'])
    voiture_garee('police', cx - 9.0, cz + 10.0, 180)
    voiture_garee('police', cx - 4.5, cz + 10.0, 180)
    voiture_garee('police', cx + 9.0, cz + 10.0, 180)
    lieu('police', cx + 2.0, cz + 3.0, 180.0)
    lieu('police_arrivee', cx + 2.25, cz + 10.0, 0.0)
    lampadaires(bx, bz)

def bloc_parc(bx, bz):
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['herbe2'])
    sol(cx - DEMI_INT, cx + DEMI_INT, cz - 1.3, cz + 1.3, Y_TROTTOIR + 0.01, C['sable2'])
    sol(cx - 1.3, cx + 1.3, cz - DEMI_INT, cz - 1.3, Y_TROTTOIR + 0.01, C['sable2'])
    sol(cx - 1.3, cx + 1.3, cz + 1.3, cz + DEMI_INT, Y_TROTTOIR + 0.01, C['sable2'])
    for (dx, dz) in ((-11, -11), (11, -11), (-11, 11), (11, 11), (-5, -6), (6, 5)):
        palmier(cx + dx + random.uniform(-1.5, 1.5), cz + dz + random.uniform(-1.5, 1.5))
    for (dx, dz) in ((-13, 5), (13, -5), (5, -13), (-6, 12)):
        poser('sub', 'tree-large', cx + dx, cz + dz, random.uniform(0, 360), 10.0, collision=False)
        collision(cx + dx, cz + dz, 0.4, 0.4, 5.0)
    lampadaires(bx, bz)

def bloc_place(bx, bz):
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['promenade'])
    # damier discret et parasols
    for i in range(-2, 3):
        for j in range(-2, 3):
            if (i + j) % 2 == 0:
                sol(cx + i * 6 - 3, cx + i * 6 + 3, cz + j * 6 - 3, cz + j * 6 + 3, Y_TROTTOIR + 0.01, C['dalle'])
    for (dx, dz) in ((-14, -14), (14, -14), (-14, 14), (14, 14), (0, -14), (0, 14)):
        palmier(cx + dx, cz + dz)
    for (dx, dz) in ((-8, -5), (8, -5), (-8, 6), (8, 6), (0, 0)):
        poser('com', random.choice(['detail-parasol-a', 'detail-parasol-b']), cx + dx, cz + dz, random.uniform(0, 360), 6.0, collision=False)
        collision(cx + dx, cz + dz, 0.25, 0.25, 2.5)
    lieu('place', cx, cz + 9.0, 0.0)
    lampadaires(bx, bz)

def bloc_motel(bx, bz):
    """Motel Flamingo : bâtiments bas en U, parking au milieu, ouvert vers Ocean Drive."""
    cx, cz = centre_bloc(bx, bz)
    socle(bx, bz, C['parking'])
    lo, hi = facade('com', 'building-e', cx, cz, 'N', 0.0, 30.0, case='com_rose', retrait=0.8)
    neons.append([cx, hi[1] + 0.5, hi[2] + 0.15, 7.0, 0.5, 0.15, 0])
    lo2, hi2 = facade('com', 'building-c', cx, cz, 'O', 6.0, 14.0, case='com_rose', retrait=0.8)
    lo3, hi3 = facade('com', 'building-c', cx, cz, 'E', 6.0, 14.0, case='com_turq', retrait=0.8)
    for k in range(4):
        x = cx - 6.75 + k * 4.5
        sol(x - 0.08, x + 0.08, cz + 2.0, cz + 8.0, Y_TROTTOIR + 0.02, C['blanc'])
    voiture_garee('sedan', cx - 4.5, cz + 5.0, 180)
    voiture_garee('suv', cx + 4.5, cz + 5.0, 180)
    palmier(cx - 15, cz + 16.0)
    palmier(cx + 15, cz + 16.0)
    lieu('motel', cx, cz - 1.5, 180.0)
    lieu('motel_parking', cx, cz + 12.5, 0.0)

def blocs():
    for bz in range(NB_BZ):
        for bx in range(NB_BX):
            t = PLAN[bz][bx]
            {'COM': bloc_com, 'DT': bloc_dt, 'SUB': bloc_sub, 'IND': bloc_ind, 'DOCK': bloc_dock, 'ARENE': bloc_arene,
             'DEPOT': bloc_depot, 'POLICE': bloc_police, 'PARC': bloc_parc, 'PLACE': bloc_place, 'MOTEL': bloc_motel,
             'HOTEL': lambda a, b: bloc_com(a, b, True), 'MAISON': lambda a, b: bloc_sub(a, b, True)}[t](bx, bz)

# ---------------------------------------------------------------- bords : quais, plage, pont
X0, X1 = XS[0] - DEMI_RUE, XS[-1] + DEMI_RUE        # bords extérieurs des rues
Z0, Z1 = ZS[0] - DEMI_RUE, ZS[-1] + DEMI_RUE
BORD = 3.0                                          # trottoir extérieur
PLAGE_Z0 = Z1 + 11.0                                # début du sable
PLAGE_Z1 = Z1 + 41.0                                # bord de l'eau
PONT_X = XS[4]

def bords():
    y = Y_TROTTOIR
    # trottoirs extérieurs ouest, est et nord, avec un muret
    sol(X0 - BORD, X0, Z0 - BORD, Z1, y, C['trottoir'])
    sol(X1, X1 + BORD, Z0 - BORD, Z1, y, C['trottoir'])
    sol(X0, PONT_X - DEMI_RUE, Z0 - BORD, Z0, y, C['trottoir'])
    sol(PONT_X + DEMI_RUE, X1, Z0 - BORD, Z0, y, C['trottoir'])
    m = 0.5
    def muret(x0, x1, z0, z1):
        if x1 - x0 > 60:
            xm = (x0 + x1) / 2; muret(x0, xm, z0, z1); muret(xm, x1, z0, z1); return
        if z1 - z0 > 60:
            zm = (z0 + z1) / 2; muret(x0, x1, z0, zm); muret(x0, x1, zm, z1); return
        boite(x0, x1, -2.0, 0.95, z0, z1, C['beton'], C['blanc'])
    muret(X0 - BORD - m, X0 - BORD, Z0 - BORD - m, PLAGE_Z0)
    muret(X1 + BORD, X1 + BORD + m, Z0 - BORD - m, PLAGE_Z0)
    muret(X0 - BORD, PONT_X - DEMI_RUE, Z0 - BORD - m, Z0 - BORD)
    muret(PONT_X + DEMI_RUE, X1 + BORD, Z0 - BORD - m, Z0 - BORD)
    # Ocean Drive : trottoir, bande de palmiers, promenade rose, puis le sable
    sol(X0 - BORD, X1 + BORD, Z1, Z1 + 3.0, y, C['trottoir'])
    sol(X0 - BORD, X1 + BORD, Z1 + 3.0, Z1 + 6.0, y, C['herbe'])
    sol(X0 - BORD, X1 + BORD, Z1 + 6.0, PLAGE_Z0, y, C['promenade'])
    for i in range(len(XS) - 1):
        for dx in (-17, -6, 6, 17):
            palmier(XS[i] + PAS / 2 + dx + random.uniform(-1, 1), Z1 + 4.5)
    # plage : le sable descend doucement vers l'eau
    n = 8
    larg = (X1 + BORD + m - (X0 - BORD - m)) / n
    for k in range(n):
        xa = X0 - BORD - m + k * larg; xb = xa + larg
        quad((xa, y, PLAGE_Z0), (xa, 0.0, PLAGE_Z1), (xb, 0.0, PLAGE_Z1), (xb, y, PLAGE_Z0), C['sable'])
        quad((xa, 0.0, PLAGE_Z1), (xa, -2.0, PLAGE_Z1 + 30), (xb, -2.0, PLAGE_Z1 + 30), (xb, 0.0, PLAGE_Z1), C['sable2'])
    for k in range(26):
        x = random.uniform(X0 + 5, X1 - 5); z = random.uniform(PLAGE_Z0 + 6, PLAGE_Z1 - 8)
        poser('com', random.choice(['detail-parasol-a', 'detail-parasol-b']), x, z, random.uniform(0, 360), 6.0, collision=False)
        collision(x, z, 0.25, 0.25, 2.5)
    for k in range(14):
        palmier(random.uniform(X0 + 5, X1 - 5), random.uniform(PLAGE_Z0 + 2, PLAGE_Z0 + 12), grand=random.random() < 0.6)
    # palmiers de l'avenue Flamingo (la rue du pont), sur les trottoirs
    for j in range(len(ZS) - 1):
        for dz in (-13, 0, 13):
            for sx in (-1, 1):
                palmier(PONT_X + sx * (DEMI_RUE + 1.4), ZS[j] + PAS / 2 + dz)
    # pont fermé vers le centre-ville, au nord
    zp = Z0 - 190.0
    sol(PONT_X - DEMI_RUE, PONT_X + DEMI_RUE, zp, Z0 - 95, 0.0, C['asphalte'], loin=True)
    sol(PONT_X - DEMI_RUE, PONT_X + DEMI_RUE, Z0 - 95, Z0, 0.0, C['asphalte'])
    for sx in (-1, 1):
        xa = PONT_X + sx * DEMI_RUE; xb = xa + sx * 0.5
        boite(min(xa, xb), max(xa, xb), -0.6, 0.95, Z0 - 95, Z0 - BORD, C['beton'], C['blanc'])
        boite(min(xa, xb), max(xa, xb), -0.6, 0.95, zp, Z0 - 95, C['beton'], C['blanc'], loin=True)
    for k in range(6):
        z = Z0 - 20 - k * 30
        boite(PONT_X - 2.5, PONT_X + 2.5, -3.0, -0.05, z - 1.5, z + 1.5, C['beton_sombre'], loin=k >= 3)
    boite(PONT_X - DEMI_RUE - 0.5, PONT_X + DEMI_RUE + 0.5, -0.6, -0.02, zp, Z0 - 95, C['beton_sombre'], loin=True)
    for k in range(5):
        poser('rue', 'construction-barrier', PONT_X - 4.0 + k * 2.0, Z0 - 9.0, 90, 8.5, collision=False)
    for k in range(4):
        poser('rue', 'construction-cone', PONT_X - 3.0 + k * 2.0, Z0 - 6.5, 0, 7.0, collision=False)
    collision(PONT_X, Z0 - 9.0, DEMI_RUE + 1.0, 0.6, 3.0)
    # centre-ville lointain, de l'autre côté de l'eau
    sol(-330, 330, zp - 150, zp, 0.0, C['ile'], loin=True)
    quad((-330, -2.0, zp), (330, -2.0, zp), (330, 0.0, zp), (-330, 0.0, zp), C['beton_sombre'], loin=True)
    for k in range(16):
        x = -300 + k * 40 + random.uniform(-8, 8)
        nom = random.choice(['low-detail-building-a', 'low-detail-building-b', 'low-detail-building-c', 'low-detail-building-wide-a', 'low-detail-building-wide-b'])
        poser('com', nom, x, zp - random.uniform(25, 90), random.choice([0, 180]), random.uniform(34, 62), collision=False, loin=True,
              case=random.choice(['com', 'com_turq', 'com_rose']))

# ---------------------------------------------------------------- écriture
def ecrire_glb(chemin, m):
    pos = np.vstack(m.pos); nor = np.vstack(m.nor); uv = np.vstack(m.uv); idx = np.concatenate(m.idx)
    blobs = [pos.astype('<f4').tobytes(), nor.astype('<f4').tobytes(), uv.astype('<f4').tobytes(), idx.astype('<u2' if len(pos) < 65536 else '<u4').tobytes()]
    vues = []; off = 0; binaire = b''
    for b in blobs:
        vues.append({'buffer': 0, 'byteOffset': off, 'byteLength': len(b)})
        binaire += b; off += len(b)
        while off % 4:
            binaire += b'\0'; off += 1
    vues[0]['target'] = vues[1]['target'] = vues[2]['target'] = 34962
    vues[3]['target'] = 34963
    j = {
        'asset': {'version': '2.0', 'generator': 'Neon Bay - construire_ville.py'},
        'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0, 'name': os.path.basename(chemin)[:-4]}],
        'meshes': [{'primitives': [{'attributes': {'POSITION': 0, 'NORMAL': 1, 'TEXCOORD_0': 2}, 'indices': 3, 'material': 0}]}],
        'materials': [{'name': 'ville', 'pbrMetallicRoughness': {'baseColorTexture': {'index': 0}, 'metallicFactor': 0.0, 'roughnessFactor': 0.9}}],
        'textures': [{'sampler': 0, 'source': 0}], 'samplers': [{'magFilter': 9729, 'minFilter': 9987}],
        'images': [{'uri': 'atlas.png'}],
        'buffers': [{'byteLength': len(binaire)}], 'bufferViews': vues,
        'accessors': [
            {'bufferView': 0, 'componentType': 5126, 'count': len(pos), 'type': 'VEC3', 'min': pos.min(0).tolist(), 'max': pos.max(0).tolist()},
            {'bufferView': 1, 'componentType': 5126, 'count': len(nor), 'type': 'VEC3'},
            {'bufferView': 2, 'componentType': 5126, 'count': len(uv), 'type': 'VEC2'},
            {'bufferView': 3, 'componentType': 5123 if len(pos) < 65536 else 5125, 'count': len(idx), 'type': 'SCALAR'},
        ],
    }
    texte = json.dumps(j, separators=(',', ':')).encode()
    while len(texte) % 4:
        texte += b' '
    total = 12 + 8 + len(texte) + 8 + len(binaire)
    with open(chemin, 'wb') as f:
        f.write(struct.pack('<4sII', b'glTF', 2, total))
        f.write(struct.pack('<I4s', len(texte), b'JSON')); f.write(texte)
        f.write(struct.pack('<I4s', len(binaire), b'BIN\0')); f.write(binaire)
    return len(pos), len(idx) // 3

rues()
blocs()
bords()

for f in os.listdir(SORTIE):
    if f.startswith('morceau_') or f in ('atlas.png', 'ville.json'):
        os.remove(os.path.join(SORTIE, f))
liste = []
total_s = total_t = 0
for cle in sorted(morceaux, key=lambda c: (str(c[0]), c[1])):
    m = morceaux[cle]
    nom = 'morceau_loin.glb' if cle[0] == 'loin' else 'morceau_%d%d.glb' % cle
    s, t = ecrire_glb(os.path.join(SORTIE, nom), m)
    pos = np.vstack(m.pos)
    liste.append({'fichier': nom, 'centre': [round(float(pos[:, 0].mean()), 1), round(float(pos[:, 2].mean()), 1)], 'loin': cle[0] == 'loin'})
    total_s += s; total_t += t
    print('%-18s %7d sommets %7d triangles' % (nom, s, t))
atlas.convert('RGB').save(os.path.join(SORTIE, 'atlas.png'), optimize=True)

donnees = {
    'xs': XS, 'zs': ZS, 'demi_rue': DEMI_RUE, 'demi_bloc': DEMI_BLOC, 'pas': PAS,
    'limites': [X0 - BORD, X1 + BORD, Z0 - BORD, PLAGE_Z1 + 1.0],
    'plage': [PLAGE_Z0, PLAGE_Z1],
    'plan': PLAN, 'morceaux': liste, 'collisions': collisions, 'lieux': lieux,
    'neons': [[round(v, 2) for v in n[:6]] + [n[6]] for n in neons],
}
with open(os.path.join(SORTIE, 'ville.json'), 'w') as f:
    json.dump(donnees, f, separators=(',', ':'))
print('total : %d sommets, %d triangles, %d modèles, %d collisions, %d couleurs, %d néons' % (total_s, total_t, compte['modeles'], len(collisions), len(PALETTE), len(neons)))
print('lieux :', lieux)
