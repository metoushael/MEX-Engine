#!/usr/bin/env python3
"""Réunit un modèle .gltf, son fichier .bin et son image en un seul fichier .glb.

    python3 gltf_vers_glb.py modele.gltf modele.glb
"""
import json
import os
import struct
import sys


def convertir(entree, sortie):
    dossier = os.path.dirname(entree)
    g = json.load(open(entree, encoding='utf-8'))
    donnees = bytearray()
    decalages = []
    for tampon in g.get('buffers', []):
        while len(donnees) % 4:
            donnees.append(0)
        decalages.append(len(donnees))
        donnees += open(os.path.join(dossier, tampon['uri']), 'rb').read()
    for vue in g.get('bufferViews', []):
        vue['byteOffset'] = vue.get('byteOffset', 0) + decalages[vue.get('buffer', 0)]
        vue['buffer'] = 0
    for image in g.get('images', []):
        if 'uri' in image and not image['uri'].startswith('data:'):
            contenu = open(os.path.join(dossier, image['uri']), 'rb').read()
            while len(donnees) % 4:
                donnees.append(0)
            g['bufferViews'].append({'buffer': 0, 'byteOffset': len(donnees), 'byteLength': len(contenu)})
            donnees += contenu
            image['name'] = os.path.splitext(image.pop('uri'))[0]
            image['bufferView'] = len(g['bufferViews']) - 1
            image.setdefault('mimeType', 'image/png')
    while len(donnees) % 4:
        donnees.append(0)
    g['buffers'] = [{'byteLength': len(donnees)}]
    texte = json.dumps(g, separators=(',', ':')).encode('utf-8')
    while len(texte) % 4:
        texte += b' '
    with open(sortie, 'wb') as f:
        f.write(b'glTF' + struct.pack('<II', 2, 28 + len(texte) + len(donnees)))
        f.write(struct.pack('<I', len(texte)) + b'JSON' + texte)
        f.write(struct.pack('<I', len(donnees)) + b'BIN\x00' + bytes(donnees))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    convertir(sys.argv[1], sys.argv[2])
    print(sys.argv[2], os.path.getsize(sys.argv[2]), 'octets')
