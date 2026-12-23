Mikktspace (Morten S. Mikkelsen)
=================================

Provenance:
- Repository : https://github.com/mmikk/MikkTSpace
- Commit     : 3e895b49d05ea07e4c2133156cfa94369e19e409 (2020-03-25)
- Archive    : https://codeload.github.com/mmikk/MikkTSpace/tar.gz/3e895b49d05ea07e4c2133156cfa94369e19e409
- Blob SHA   : mikktspace.h = 52c44a713c60ebff71133a41e0711bbf7199fc5e
               mikktspace.c = 0342ae0146f1e14854ad8d3309bbbc3d27adc9bc

License:
- zlib license (see LICENSE.txt, extracted verbatim from the upstream header).

Modifications in MEX Engine:
- mikktspace.h : unchanged.
- mikktspace.c : added a modification notice banner after the original license
  header and fixed 2 occurrences of undefined behavior triggered by UBSan
  (when t == 0, uSeed >> 32 on a 32-bit unsigned int):
    before: t=(uSeed<<t)|(uSeed>>(32-t));
    after : t=(uSeed<<t)|(uSeed>>((32-t)&31));
  Verified under ASan+UBSan and bitwise-identical tangent output on test glBs.
