# Lecture / écriture minimale de fichiers .glb (maillages seulement).
import json, struct
import numpy as np

CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}

class Glb:
    def __init__(self, path):
        d = open(path, 'rb').read()
        n = struct.unpack('<I', d[12:16])[0]
        self.j = json.loads(d[20:20 + n])
        self.bin = d[20 + n + 8:]

    def acc(self, i):
        a = self.j['accessors'][i]
        bv = self.j['bufferViews'][a['bufferView']]
        dt = np.dtype(CT[a['componentType']])
        nc = NC[a['type']]
        off = bv.get('byteOffset', 0) + a.get('byteOffset', 0)
        stride = bv.get('byteStride', 0)
        if stride and stride != dt.itemsize * nc:
            out = np.zeros((a['count'], nc), dtype=dt)
            for k in range(a['count']):
                out[k] = np.frombuffer(self.bin, dtype=dt, count=nc, offset=off + k * stride)
        else:
            out = np.frombuffer(self.bin, dtype=dt, count=a['count'] * nc, offset=off).reshape(a['count'], nc)
        if a.get('normalized'):
            out = out.astype(np.float32) / np.iinfo(dt).max
        return out

    def node_matrix(self, n):
        nd = self.j['nodes'][n]
        if 'matrix' in nd:
            return np.array(nd['matrix'], dtype=np.float64).reshape(4, 4).T
        t = nd.get('translation', [0, 0, 0]); r = nd.get('rotation', [0, 0, 0, 1]); s = nd.get('scale', [1, 1, 1])
        x, y, z, w = r
        R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                      [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                      [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
        M = np.eye(4)
        M[:3, :3] = R * np.array(s)
        M[:3, 3] = t
        return M

    def primitives(self):
        """Rend une liste de (positions Nx3, normales Nx3, uv Nx2 ou None, indices, materiau dict)."""
        out = []
        scene = self.j['scenes'][self.j.get('scene', 0)]
        def walk(n, M):
            nd = self.j['nodes'][n]
            M2 = M @ self.node_matrix(n)
            if 'mesh' in nd:
                for pr in self.j['meshes'][nd['mesh']]['primitives']:
                    at = pr['attributes']
                    pos = self.acc(at['POSITION']).astype(np.float64)
                    pos = pos @ M2[:3, :3].T + M2[:3, 3]
                    if 'NORMAL' in at:
                        nor = self.acc(at['NORMAL']).astype(np.float64) @ np.linalg.inv(M2[:3, :3])
                    else:
                        nor = None
                    uv = self.acc(at['TEXCOORD_0']).astype(np.float64) if 'TEXCOORD_0' in at else None
                    idx = self.acc(pr['indices']).reshape(-1).astype(np.int64) if 'indices' in pr else np.arange(len(pos))
                    mat = self.j['materials'][pr['material']] if 'material' in pr else {}
                    out.append((pos, nor, uv, idx, mat))
            for c in nd.get('children', []):
                walk(c, M2)
        for n in scene['nodes']:
            walk(n, np.eye(4))
        return out
