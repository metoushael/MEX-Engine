# ImGuiColorTextEdit

Éditeur de texte à coloration syntaxique pour Dear ImGui, de Johan A. Goossens
(<https://github.com/goossens/ImGuiColorTextEdit>, licence MIT, voir `LICENSE.txt`).
Il sert à l'onglet « Script » de l'éditeur MEX.

Fichiers repris tels quels de la branche `master` (novembre 2026) : `TextEditor.cpp`,
`TextEditor.h`, `TextEditorLanguages.h` et le dossier `languages/`.

Quatre modifications, marquées « MEX : » dans `TextEditor.cpp` :

- `renderFindReplace` : fond opaque pour la fenêtre de recherche ;
- `handleCharacter` : taper un fermant déjà présent après le curseur passe par-dessus au lieu
  de le doubler ; pas de fermant automatique devant un mot, ni de second guillemet après une
  lettre (apostrophe) ;
- `autoIndentAllCursors` : dans un langage à blocs indentés, la ligne qui suit un « : » final
  est indentée d'un cran ;
- `renderCurrentLineHighlight` : la surbrillance de la ligne courante est placée par rapport
  à la fenêtre de l'éditeur et non au bord gauche de l'écran.

Les langages propres à MEX (MexScript, JavaScript) sont définis dans
`editor/editor_code_languages.cpp`, pas ici.
