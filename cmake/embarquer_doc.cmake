# Incorpore la documentation à l'éditeur : chaque fichier (pages Markdown, captures d'écran)
# devient un tableau d'octets dans un fichier C++. Appelé pendant la compilation :
#   cmake -DRACINE=<dossier des sources> -DLISTE=<fichier> -DSORTIE=<fichier.cpp>
#         -P cmake/embarquer_doc.cmake
# LISTE est un fichier texte : un chemin par ligne, depuis la racine des sources.
# Des tableaux d'octets, et non des chaînes : une image n'est pas du texte, et Visual Studio
# limite la longueur d'une chaîne littérale.
file(STRINGS "${LISTE}" liste)
set(code "// Produit par cmake/embarquer_doc.cmake depuis README.md et docs/ : ne pas modifier.\n#include \"editor/editor_doc_markdown.h\"\n\n")
set(lignes "")
set(index 0)
foreach(fichier ${liste})
	file(READ "${RACINE}/${fichier}" octets HEX)
	string(LENGTH "${octets}" longueur)
	math(EXPR taille "${longueur} / 2")
	string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," octets "${octets}")
	# Un octet nul de plus : les pages se lisent aussi comme des chaînes C.
	string(APPEND code "static const unsigned char MEX_DOC_DATA_${index}[] = {${octets}0x00};\n")
	string(APPEND lignes "\t{ \"${fichier}\", MEX_DOC_DATA_${index}, ${taille}u },\n")
	math(EXPR index "${index} + 1")
endforeach()
string(APPEND code "\nconst int MEX_DOC_FILE_COUNT = ${index};\nconst MexDocFile MEX_DOC_FILES[] = {\n${lignes}\t{ nullptr, nullptr, 0u },\n};\n")
file(WRITE "${SORTIE}" "${code}")
