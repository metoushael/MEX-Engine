# Incorpore au moteur les fichiers d'aide du pont vers Lua, JavaScript, Python et C#
# (modules/pont/aides) : MEX reste un seul fichier et les réécrit sur le disque au besoin.
#   cmake -DDOSSIER=<modules/pont/aides> -DSORTIE=<fichier.cpp> -P cmake/embarquer_pont.cmake
file(GLOB fichiers RELATIVE "${DOSSIER}" "${DOSSIER}/*")
list(SORT fichiers)
set(code "// Produit par cmake/embarquer_pont.cmake depuis modules/pont/aides : ne pas modifier.\n#include \"modules/pont/pont.h\"\n\n")
set(lignes "")
set(index 0)
foreach(fichier ${fichiers})
	file(READ "${DOSSIER}/${fichier}" octets HEX)
	string(LENGTH "${octets}" longueur)
	math(EXPR taille "${longueur} / 2")
	string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," octets "${octets}")
	string(APPEND code "static const unsigned char PONT_AIDE_${index}[] = {${octets}0x00};\n")
	string(APPEND lignes "\t{ \"${fichier}\", PONT_AIDE_${index}, ${taille}u },\n")
	math(EXPR index "${index} + 1")
endforeach()
string(APPEND code "\nconst PontAide PONT_AIDES[] = {\n${lignes}\t{ nullptr, nullptr, 0u },\n};\n")
file(WRITE "${SORTIE}" "${code}")
