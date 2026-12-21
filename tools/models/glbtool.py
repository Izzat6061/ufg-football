"""Minimal GLB 2.0 read/modify/write helpers (UFG Football 2027 model preparation).
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-05.
"""
import json
import struct
from pathlib import Path

import numpy as np

COMPONENT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32,
             5126: np.float32}
WIDTH = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}


class GLB:
    def __init__(self, path):
        raw = Path(path).read_bytes()
        assert raw[:4] == b'glTF'
        at, self.json, self.bin = 12, None, b''
        while at < len(raw):
            size, kind = struct.unpack_from('<II', raw, at)
            chunk = raw[at + 8:at + 8 + size]
            if kind == 0x4E4F534A:
                self.json = json.loads(chunk)
            elif kind == 0x004E4942:
                self.bin = bytearray(chunk)
            at += 8 + size

    def accessor(self, index):
        a = self.json['accessors'][index]
        view = self.json['bufferViews'][a['bufferView']]
        dtype = np.dtype(COMPONENT[a['componentType']])
        width = WIDTH[a['type']]
        start = view.get('byteOffset', 0) + a.get('byteOffset', 0)
        stride = view.get('byteStride', width * dtype.itemsize)
        if stride == width * dtype.itemsize:
            out = np.frombuffer(self.bin, dtype, a['count'] * width, start).reshape(a['count'], width)
        else:
            rows = [np.frombuffer(self.bin, dtype, width, start + i * stride) for i in range(a['count'])]
            out = np.array(rows)
        return out.copy()

    def add_view(self, data: bytes, target=None):
        while len(self.bin) % 4:
            self.bin.append(0)
        view = {'buffer': 0, 'byteOffset': len(self.bin), 'byteLength': len(data)}
        if target:
            view['target'] = target
        self.bin.extend(data)
        self.json['bufferViews'].append(view)
        return len(self.json['bufferViews']) - 1

    def add_indices(self, indices):
        data = np.asarray(indices, np.uint32).tobytes()
        view = self.add_view(data, 34963)
        self.json['accessors'].append({'bufferView': view, 'componentType': 5125,
                                       'count': int(len(indices)), 'type': 'SCALAR'})
        return len(self.json['accessors']) - 1

    def image_bytes(self, index):
        im = self.json['images'][index]
        v = self.json['bufferViews'][im['bufferView']]
        return bytes(self.bin[v.get('byteOffset', 0):v.get('byteOffset', 0) + v['byteLength']])

    def replace_image(self, index, data: bytes, mime):
        self.json['images'][index]['bufferView'] = self.add_view(data)
        self.json['images'][index]['mimeType'] = mime

    def save(self, path):
        # Drop unreferenced buffer views by rebuilding the binary (keeps the file small).
        used = set()
        for a in self.json.get('accessors', []):
            if 'bufferView' in a:
                used.add(a['bufferView'])
        for im in self.json.get('images', []):
            if 'bufferView' in im:
                used.add(im['bufferView'])
        remap, blob, views = {}, bytearray(), []
        for i, v in enumerate(self.json['bufferViews']):
            if i not in used:
                continue
            data = self.bin[v.get('byteOffset', 0):v.get('byteOffset', 0) + v['byteLength']]
            while len(blob) % 4:
                blob.append(0)
            nv = dict(v)
            nv['byteOffset'] = len(blob)
            blob.extend(data)
            remap[i] = len(views)
            views.append(nv)
        for a in self.json.get('accessors', []):
            if 'bufferView' in a:
                a['bufferView'] = remap[a['bufferView']]
        for im in self.json.get('images', []):
            if 'bufferView' in im:
                im['bufferView'] = remap[im['bufferView']]
        self.json['bufferViews'] = views
        self.json['buffers'] = [{'byteLength': len(blob)}]
        text = json.dumps(self.json, separators=(',', ':')).encode()
        text += b' ' * (-len(text) % 4)
        while len(blob) % 4:
            blob.append(0)
        body = struct.pack('<II', len(text), 0x4E4F534A) + text + struct.pack('<II', len(blob), 0x004E4942) + bytes(blob)
        Path(path).write_bytes(struct.pack('<III', 0x46546C67, 2, 12 + len(body)) + body)
