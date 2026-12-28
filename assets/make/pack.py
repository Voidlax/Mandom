# py -3 pack.py : atlas.png + rects.json + mesh.npz -> ../atlas.bin ../mesh.bin ../../src/atlas.h
import ctypes, json, os
import numpy as np
from PIL import Image

here = os.path.dirname(os.path.abspath(__file__))
cab = ctypes.WinDLL('cabinet')
LZMS = 5  # 4 is quicker but 30% bigger


def squeeze(data, name):
    h = ctypes.c_void_p()
    assert cab.CreateCompressor(LZMS, None, ctypes.byref(h))
    need = ctypes.c_size_t()
    cab.Compress(h, data, ctypes.c_size_t(len(data)), None, ctypes.c_size_t(0), ctypes.byref(need))
    out = ctypes.create_string_buffer(need.value)
    assert cab.Compress(h, data, ctypes.c_size_t(len(data)), out, need, ctypes.byref(need))
    cab.CloseCompressor(h)
    open(os.path.join(here, '..', name), 'wb').write(out.raw[:need.value])
    print(name, len(data), '->', need.value)


im = np.asarray(Image.open(os.path.join(here, 'atlas.png')).convert('RGBA')).astype(np.float32) / 255
im = np.concatenate([im[..., :3] * im[..., 3:], im[..., 3:]], 2)
H, W = im.shape[:2]
levels = 6
parts = [np.array([W, H, levels, 0], np.uint32).tobytes()]
for k in range(levels):
    parts.append((im * 255 + .5).astype(np.uint8).tobytes())
    im = (im[0::2, 0::2] + im[1::2, 0::2] + im[0::2, 1::2] + im[1::2, 1::2]) / 4
squeeze(b''.join(parts), 'atlas.bin')

z = np.load(os.path.join(here, 'mesh.npz'))
v = np.zeros(len(z['P']), np.dtype([('p', '3f4'), ('n', '3f4'), ('e', '3f4'), ('m', 'u4'), ('t', 'u4')]))
v['p'], v['n'], v['e'], v['m'], v['t'] = z['P'], z['N'], z['E'], z['M'], z['T']
squeeze(np.array([len(v), len(z['I']), 0, 0], np.uint32).tobytes() + v.tobytes() + z['I'].astype(np.uint32).tobytes(), 'mesh.bin')

names = {'do': 'Do', 'gu': 'Gu', 'oo': 'Oo', 'o1': 'O1', 'o2': 'O2', 'go1': 'Go1', 'go2': 'Go2', 'go3': 'Go3', 'go4': 'Go4', 'name': 'Name',
         '60g': 'SixtyGreen', '60r': 'SixtyRed', '5g': 'FiveGreen', '5r': 'FiveRed', 'b1': 'Only', 'b2': 'NoMore', 'b3': 'TurnBack', 'b4': 'Ability'}
r = json.load(open(os.path.join(here, 'rects.json')))
lines = ['// Written by assets/make/pack.py: where each letter is in the atlas, in pixels.', '#pragma once', '', 'namespace atlas {', '',
         'struct Rect { float x, y, w, h; };', f'constexpr float kWide = {W}, kHigh = {H};']
lines += ['constexpr Rect k%s{%d, %d, %d, %d};' % (names[k], *r[k]) for k in r]
lines += ['', '}  // namespace atlas', '']
open(os.path.join(here, '..', '..', 'src', 'atlas.h'), 'w', newline='\r\n').write('\n'.join(lines))
