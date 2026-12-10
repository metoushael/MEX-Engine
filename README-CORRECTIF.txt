CORRECTIF CI — MEX-Engine (commit 8d7d993 « mobile fix »)
========================================================
Cause de l'échec du workflow « Compilation et publication » :
L'étape « Compilation (Linux, Windows) » échouait (exit 1) car
main/main.cpp contenait deux appels à std::filesystem::path::u8string().

En C++20+ (le projet compile en -std=c++23), u8string() renvoie
std::u8string (basic_string<char8_t>), qui n'est pas convertible en
String (std::string). Le runner ubuntu-24.04 utilise gcc-13, qui
traite cela comme une erreur de compilation fatale :

  main/main.cpp:614: error: invalid initialization of reference of type
    'const String&' from expression of type 'std::u8string'
  main/main.cpp:632: error: conversion from 'basic_string<char8_t>'
    to non-scalar type 'basic_string<char>' requested

CORRECTIF (2 lignes) : remplacer .u8string() par .string(), qui renvoie
directement std::string.

  Ligne 614 : p_path.lexically_normal().u8string()  ->  .string()
  Ligne 632 : path.filename().u8string()             ->  .string()

Vérifié : compilation OK avec gcc-13 (13.3.0, identique au runner
ubuntu-24.04), flags CI (MEX_VENDORED_SDL=ON, MEX_STATIC_RUNTIME=ON).

Contenu : main/main.cpp (fichier corrigé, à écraser dans le repo).
