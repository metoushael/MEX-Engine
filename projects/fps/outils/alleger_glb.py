#!/usr/bin/env python3
"""Allège un fichier .glb : ne garde que les animations nommées, puis retire du fichier
les données qui ne servent plus. Les modèles de personnages KayKit pèsent 4,8 Mo avec leurs
95 animations ; avec les 16 dont le jeu se sert, ils tombent sous 1 Mo et se chargent plus vite.

    python3 alleger_glb.py entree.glb sortie.glb Idle Walking_A Running_A ...
"""
import json
import struct
import sys


def lire(chemin):
    d = open(chemin, 'rb').read()
    assert d[:4] == b'glTF', 'pas un fichier .glb'
    taille_json = struct.unpack('<I', d[12:16])[0]
    g = json.loads(d[20:20 + taille_json])
    debut = 20 + taille_json
    taille_bin = struct.unpack('<I', d[debut:debut + 4])[0]
    return g, d[debut + 8:debut + 8 + taille_bin]


def alleger(g, donnees, gardees):
    presentes = [a.get('name') for a in g.get('animations', [])]
    for nom in gardees:
        if nom not in presentes:
            sys.exit('animation introuvable : ' + nom)
    g['animations'] = [a for a in g.get('animations', []) if a.get('name') in gardees]
    if not g['animations']:
        del g['animations']

    # Accesseurs encore utilisés.
    utiles = set()
    for m in g.get('meshes', []):
        for p in m['primitives']:
            utiles.update(p['attributes'].values())
            if 'indices' in p:
                utiles.add(p['indices'])
            for cible in p.get('targets', []):
                utiles.update(cible.values())
    for s in g.get('skins', []):
        if 'inverseBindMatrices' in s:
            utiles.add(s['inverseBindMatrices'])
    for a in g.get('animations', []):
        for s in a['samplers']:
            utiles.add(s['input'])
            utiles.add(s['output'])
    ordre = sorted(utiles)
    nouveau = {ancien: i for i, ancien in enumerate(ordre)}
    for m in g.get('meshes', []):
        for p in m['primitives']:
            p['attributes'] = {k: nouveau[v] for k, v in p['attributes'].items()}
            if 'indices' in p:
                p['indices'] = nouveau[p['indices']]
            p['targets'] = [{k: nouveau[v] for k, v in c.items()} for c in p.get('targets', [])]
            if not p['targets']:
                del p['targets']
    for s in g.get('skins', []):
        if 'inverseBindMatrices' in s:
            s['inverseBindMatrices'] = nouveau[s['inverseBindMatrices']]
    for a in g.get('animations', []):
        for s in a['samplers']:
            s['input'] = nouveau[s['input']]
            s['output'] = nouveau[s['output']]
    g['accessors'] = [g['accessors'][i] for i in ordre]

    # Vues encore utilisées, recopiées bout à bout (alignées sur 4 octets).
    vues = set(a['bufferView'] for a in g['accessors'] if 'bufferView' in a)
    vues.update(i['bufferView'] for i in g.get('images', []) if 'bufferView' in i)
    ordre_vues = sorted(vues)
    nouvelle_vue = {ancien: i for i, ancien in enumerate(ordre_vues)}
    sortie = bytearray()
    nouvelles = []
    for ancien in ordre_vues:
        v = dict(g['bufferViews'][ancien])
        debut = v.get('byteOffset', 0)
        morceau = donnees[debut:debut + v['byteLength']]
        while len(sortie) % 4:
            sortie.append(0)
        v['byteOffset'] = len(sortie)
        v['buffer'] = 0
        sortie += morceau
        nouvelles.append(v)
    while len(sortie) % 4:
        sortie.append(0)
    g['bufferViews'] = nouvelles
    for a in g['accessors']:
        if 'bufferView' in a:
            a['bufferView'] = nouvelle_vue[a['bufferView']]
    for i in g.get('images', []):
        if 'bufferView' in i:
            i['bufferView'] = nouvelle_vue[i['bufferView']]
    g['buffers'] = [{'byteLength': len(sortie)}]
    return g, bytes(sortie)


def ecrire(chemin, g, donnees):
    texte = json.dumps(g, separators=(',', ':')).encode('utf-8')
    while len(texte) % 4:
        texte += b' '
    total = 12 + 8 + len(texte) + 8 + len(donnees)
    with open(chemin, 'wb') as f:
        f.write(b'glTF' + struct.pack('<II', 2, total))
        f.write(struct.pack('<I', len(texte)) + b'JSON' + texte)
        f.write(struct.pack('<I', len(donnees)) + b'BIN\x00' + donnees)


if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    g, donnees = lire(sys.argv[1])
    g, donnees = alleger(g, donnees, set(sys.argv[3:]))
    ecrire(sys.argv[2], g, donnees)
    print('%s : %d animation(s), %d octets' % (sys.argv[2], len(g.get('animations', [])), len(donnees)))
