# Embarque les shaders GLSL 3D (servers/shaders/3d/*.glsl) dans un en-tête C++.
# Paramètres passés par -D : DOSSIER (source) et SORTIE (chemin du .h généré).

file(GLOB SHADER_FILES "${DOSSIER}/*.glsl")
list(SORT SHADER_FILES)

set(OUT "// Fichier généré automatiquement par cmake/embarquer_shaders.cmake.\n#pragma once\n\nnamespace EmbeddedShaders {\n\n")

foreach(F ${SHADER_FILES})
	get_filename_component(FNAME "${F}" NAME)
	string(REPLACE "." "_" SYM "${FNAME}")
	file(READ "${F}" CONTENT)
	set(OUT "${OUT}static const char ${SYM}[] = R\"MEXSH(${CONTENT})MEXSH\";\n\n")
endforeach()

set(OUT "${OUT}} // namespace EmbeddedShaders\n")
file(WRITE "${SORTIE}" "${OUT}")
