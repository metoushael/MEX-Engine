#!/usr/bin/env python3
"""Génère les sons qui ne viennent pas des packs Kenney : moteur, sirène, musique.
Écrit des boucles courtes en WAV 16 bits (le moteur les boucle en jeu).
"""
import math
import os
import struct
import wave

SONS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "actifs", "sons")
TAUX = 22050


def ecrire(nom, samples):
    chemin = os.path.join(SONS, nom)
    with wave.open(chemin, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(TAUX)
        w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples))
    print(chemin, len(samples) / TAUX, "s")


def _fondu(echantillons, largeur=220):
    for i in range(largeur):
        if i < len(echantillons):
            echantillons[i] *= i / largeur
    for i in range(largeur):
        if len(echantillons) - 1 - i >= 0:
            echantillons[-1 - i] *= i / largeur


def moteur(n):
    # Boucle de moteur : bourdonnement bas + légère montée en régime.
    out = []
    for i in range(n):
        t = i / TAUX
        frequence = 55.0 + 18.0 * math.sin(2 * math.pi * 0.25 * t)
        fase = 2 * math.pi * frequence * t
        valse = math.sin(fase) * 0.32 + math.sin(2 * fase) * 0.12 + math.sin(3 * fase) * 0.05
        souffle = 0.05 * math.sin(2 * math.pi * 11.0 * t)
        out.append(valse + souffle)
    # Fondu de fin pour boucler sans claquement.
    _fondu(out)
    return out


def sirene(n):
    # Sirène de police : deux tons qui montent et descendent.
    out = []
    for i in range(n):
        t = i / TAUX
        cycle = (t % 1.6) / 1.6
        if cycle < 0.5:
            frequence = 520.0 + 380.0 * cycle * 2
        else:
            frequence = 900.0 - 380.0 * (cycle - 0.5) * 2
        fase = 2 * math.pi * frequence * t
        enveloppe = min(1.0, t * 20.0) * min(1.0, (n / TAUX - t) * 20.0)
        out.append(0.30 * math.sin(fase) * enveloppe)
    _fondu(out)
    return out


def musique(n):
    # Petite boucle synthwave : arpège + basse, ambiance Miami.
    notes = [220.0, 277.0, 330.0, 415.0, 330.0, 277.0]
    basses = [110.0, 110.0, 82.0, 82.0]
    duree = 0.28
    out = [0.0] * n
    for k in range(int(n / TAUX / duree) + 1):
        t0 = k * duree
        if t0 * TAUX >= n:
            break
        note = notes[k % len(notes)]
        for i in range(int(duree * TAUX)):
            idx = int(t0 * TAUX) + i
            if idx >= n:
                break
            t = i / TAUX
            env = math.exp(-3.0 * t) * math.sin(2 * math.pi * note * t)
            out[idx] += 0.22 * env
        note_b = basses[(k // 2) % len(basses)]
        for i in range(int(duree * TAUX)):
            idx = int(t0 * TAUX) + i
            if idx >= n:
                break
            t = i / TAUX
            env = math.exp(-2.0 * t) * math.sin(2 * math.pi * note_b * t)
            out[idx] += 0.30 * env
    _fondu(out)
    return out


if __name__ == "__main__":
    os.makedirs(SONS, exist_ok=True)
    ecrire("moteur.wav", moteur(TAUX * 3))
    ecrire("sirene.wav", sirene(TAUX * 3))
    ecrire("musique.wav", musique(TAUX * 8))
