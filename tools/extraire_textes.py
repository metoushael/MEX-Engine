#!/usr/bin/env python3
"""Recense les textes de l'interface de l'éditeur et met à jour les fichiers de langue.

    python3 tools/extraire_textes.py            # refait editor/langues/modele.txt
    python3 tools/extraire_textes.py --etat     # textes traduits / manquants par langue
    python3 tools/extraire_textes.py --maj      # refait le modèle, puis remet chaque fichier de
                                                # langue dans le même ordre : les traductions sont
                                                # gardées, les nouveaux textes arrivent vides

Le modèle (modele.txt) liste tous les textes passés à ImGui dans editor/*.cpp, un par ligne,
suivi d'une tabulation : copiez-le sous le code de votre langue (« sw.txt », « ar.txt »...),
indiquez « @code » et « @nom », puis écrivez chaque traduction après la tabulation.
Une ligne sans traduction reste en français dans l'éditeur.
"""
import glob
import os
import re
import sys

RACINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANGUES = os.path.join(RACINE, 'editor', 'langues')
# Une chaîne C, éventuellement précédée d'une icône (ICON_X "  Texte").
APPEL = re.compile(r'ImGui::\w+\(\s*((?:ICON_\w+\s*)?"(?:[^"\\]|\\.)*"(?:\s*"(?:[^"\\]|\\.)*")*)')
AUTRES = re.compile(r'(?:TR|tr|_confirm|row|field|SetItemTooltip|SetTooltip|label|hint|centered|_notice|_accent_button|tool_button|_toggle_button|edit_bool|edit_int|edit_string|_bool_setting|_float_setting|_combo_setting|_action_setting|_open_file_dialog|_browse_dir|_open_pc_dialog)\(\s*((?:ICON_\w+\s*)?"(?:[^"\\]|\\.)*"(?:\s*"(?:[^"\\]|\\.)*")*)')
CHAINE = re.compile(r'"((?:[^"\\]|\\.)*)"')


def texte_affiche(litteral):
    brut = ''.join(CHAINE.findall(litteral))
    brut = brut.split('##')[0]
    brut = brut.strip(' ')
    # « ... » et « : » de fin sont remis par l'éditeur : la clé ne les porte pas.
    brut = re.sub(r'(\.\.\.|\s*:)+$', '', brut).strip(' ')
    return brut


# Tableaux de textes (lignes « { ..., "Texte", ... }, », « const char *x[] = { ... } ») et listes
# déroulantes (« "A\\0B\\0" ») : chaque chaîne est un texte affiché. Certains fichiers n'en font
# pas partie : la référence des classes et les outils de code restent en français, et les autres
# tableaux portent des noms de fichiers, de dossiers ou de modèles.
SANS_TABLEAUX = ('editor_doc.', 'editor_code', 'editor_export_templates', 'editor_export_web', 'editor_import',
                 'editor_agent')
LIGNE_TABLEAU = re.compile(r'^\s*\{.*\},?\s*(//.*)?$')
# « condition ? "Texte" : "Autre texte" » et « const char *NOM = "Texte"; ».
TERNAIRE = re.compile(r'\?\s*(?:ICON_\w+\s*)?"(?:[^"\\\\]|\\\\.)*"\s*:\s*(?:ICON_\w+\s*)?"')
CONSTANTE = re.compile(r'^(?:static )?const char \*(?:const )?\w+ = "')
TABLEAU = re.compile(r'const char \*(const )?\w+\[.*\]\s*=\s*\{')


def textes_des_tableaux(fichier, source):
    if os.path.basename(fichier).startswith(SANS_TABLEAUX):
        return
    for ligne in source.split('\n'):
        if re.search(r'print_|WARN_|ERR_|fail\(|message|erreur', ligne):
            continue
        if '\\0"' in ligne or LIGNE_TABLEAU.match(ligne) or TABLEAU.search(ligne) or TERNAIRE.search(ligne) or CONSTANTE.match(ligne):
            for chaine in CHAINE.findall(ligne):
                for partie in chaine.split('\\0'):
                    texte = texte_affiche('"' + partie + '"')
                    if len(texte) < 3 or not re.search(r'[A-Za-zÀ-ÿ]{3}', texte):
                        continue
                    # Identifiants, noms de fichiers : seul un mot à majuscule initiale est un texte.
                    if re.fullmatch(r'[A-Za-z0-9_./:+\-]+', texte) and not (texte[0].isupper() and texte[1:].islower()):
                        continue
                    if '%' in texte or texte.startswith('res://'):
                        continue
                    yield texte


def textes():
    trouves = {}
    for fichier in sorted(glob.glob(os.path.join(RACINE, 'editor', '*.cpp'))):
        source = open(fichier, encoding='utf-8').read()
        for texte in textes_des_tableaux(fichier, source):
            trouves.setdefault(texte, os.path.basename(fichier))
        for motif in (APPEL, AUTRES):
            for m in motif.finditer(source):
                texte = texte_affiche(m.group(1))
                if len(texte) < 2 or not re.search(r'[A-Za-zÀ-ÿ]{2}', texte):
                    continue
                if re.fullmatch(r'[%\w.\-+ ]*', texte) and '%' in texte and not re.search(r'[A-Za-zÀ-ÿ]{3}', texte.replace('%s', '').replace('%d', '')):
                    continue
                trouves.setdefault(texte, os.path.basename(fichier))
    return trouves


def lire(fichier):
    traductions = {}
    for ligne in open(fichier, encoding='utf-8').read().split('\n'):
        if not ligne or ligne[0] in '#@' or '\t' not in ligne:
            continue
        cle, valeur = ligne.split('\t', 1)
        if valeur:
            traductions[cle] = valeur
    return traductions


def main():
    tous = textes()
    if '--etat' in sys.argv:
        for fichier in sorted(glob.glob(os.path.join(LANGUES, '*.txt'))):
            if os.path.basename(fichier) == 'modele.txt':
                continue
            traduits = lire(fichier)
            presents = sum(1 for cle in tous if cle in traduits)
            print('%-10s %4d / %d textes traduits, %d ligne(s) sans texte correspondant' % (
                os.path.basename(fichier), presents, len(tous), sum(1 for cle in traduits if cle not in tous)))
        return
    os.makedirs(LANGUES, exist_ok=True)
    lignes = ['# Modèle de traduction de l\'éditeur MEX : %d textes.' % len(tous),
              '# Copiez ce fichier sous le code de votre langue (par exemple sw.txt), remplissez @code et @nom,',
              '# puis écrivez la traduction de chaque ligne après la tabulation. Lignes vides : texte laissé en français.',
              '# Gardez les « %s », « %d »... tels quels et dans le même ordre ; « \\n » marque un saut de ligne.',
              '# @police cjk : à ajouter pour le chinois, le japonais ou le coréen (police du système).',
              '@code xx', '@nom Nom de la langue', '']
    for cle in sorted(tous, key=lambda c: (tous[c], c.lower())):
        lignes.append(cle + '\t')
    open(os.path.join(LANGUES, 'modele.txt'), 'w', encoding='utf-8').write('\n'.join(lignes) + '\n')
    print('%d textes -> editor/langues/modele.txt' % len(tous))
    if '--maj' in sys.argv:
        for fichier in sorted(glob.glob(os.path.join(LANGUES, '*.txt'))):
            if os.path.basename(fichier) == 'modele.txt':
                continue
            traduits = lire(fichier)
            entete = [l for l in open(fichier, encoding='utf-8').read().split('\n') if l and l[0] in '#@']
            corps = [cle + '\t' + traduits.get(cle, '') for cle in sorted(tous, key=lambda c: (tous[c], c.lower()))]
            open(fichier, 'w', encoding='utf-8').write('\n'.join(entete + [''] + corps) + '\n')
            print('%-10s %4d / %d textes traduits' % (os.path.basename(fichier), sum(1 for c in tous if c in traduits), len(tous)))


if __name__ == '__main__':
    main()
