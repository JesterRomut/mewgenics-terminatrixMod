import os
import struct
import subprocess
import zlib
from PIL import Image

class BitWriter:
    def __init__(self):
        self.bytes = bytearray()
        self.current_byte = 0
        self.bit_pos = 0

    def write_bits(self, val, n):
        for i in range(n - 1, -1, -1):
            bit = (val >> i) & 1
            self.current_byte = (self.current_byte << 1) | bit
            self.bit_pos += 1
            if self.bit_pos == 8:
                self.bytes.append(self.current_byte)
                self.current_byte = 0
                self.bit_pos = 0

    def write_sbits(self, val, n):
        if val < 0:
            val = (1 << n) + val
        self.write_bits(val, n)

    def align(self):
        if self.bit_pos > 0:
            self.current_byte <<= (8 - self.bit_pos)
            self.bytes.append(self.current_byte)
            self.current_byte = 0
            self.bit_pos = 0

    def get_bytes(self):
        self.align()
        return bytes(self.bytes)

def nbits_signed(*vals):
    m = 0
    for v in vals:
        if v < 0:
            v = -v - 1
        m = max(m, v)
    bits = len(bin(m)) - 2 + 1
    return max(bits, 1)

def encode_rect(xmin, xmax, ymin, ymax):
    bw = BitWriter()
    nb = nbits_signed(xmin, xmax, ymin, ymax)
    bw.write_bits(nb, 5)
    bw.write_sbits(xmin, nb)
    bw.write_sbits(xmax, nb)
    bw.write_sbits(ymin, nb)
    bw.write_sbits(ymax, nb)
    return bw.get_bytes()

def encode_matrix(sx, sy, tx, ty):
    bw = BitWriter()
    bw.write_bits(1, 1)
    sx_fixed = round(sx * 65536)
    sy_fixed = round(sy * 65536)
    nb_s = nbits_signed(sx_fixed, sy_fixed)
    bw.write_bits(nb_s, 5)
    bw.write_sbits(sx_fixed, nb_s)
    bw.write_sbits(sy_fixed, nb_s)
    bw.write_bits(0, 1)
    nb_t = nbits_signed(tx, ty)
    bw.write_bits(nb_t, 5)
    bw.write_sbits(tx, nb_t)
    bw.write_sbits(ty, nb_t)
    return bw.get_bytes()

def make_tag(code, data):
    length = len(data)
    if length < 63:
        hdr = struct.pack('<H', (code << 6) | length)
        return hdr + data
    else:
        hdr = struct.pack('<HI', (code << 6) | 63, length)
        return hdr + data

def make_bitmap_tag(cid, img_path):
    im = Image.open(img_path).convert('RGBA')
    w, h = im.size
    pixels = im.load()
    raw = bytearray(w * h * 4)
    idx = 0
    for y in range(h):
        for x in range(w):
            r, g, b, a = pixels[x, y]
            if a == 0:
                raw[idx:idx+4] = b'\x00\x00\x00\x00'
            else:
                raw[idx] = a
                raw[idx + 1] = (r * a + 127) // 255
                raw[idx + 2] = (g * a + 127) // 255
                raw[idx + 3] = (b * a + 127) // 255
            idx += 4
    compressed = zlib.compress(bytes(raw), 9)
    body = struct.pack('<H B H H', cid, 5, w, h) + compressed
    return make_tag(36, body), w, h

def make_shape_tag(cid, bmp_id, img_w, img_h):
    w_twips = img_w * 20
    h_twips = img_h * 20
    xmin = - (w_twips // 2)
    xmax = xmin + w_twips
    ymin = - (h_twips // 2)
    ymax = ymin + h_twips
    dx = xmax - xmin
    dy = ymax - ymin

    out = bytearray()
    out.extend(struct.pack('<H', cid))
    out.extend(encode_rect(xmin, xmax, ymin, ymax))
    out.append(1)
    out.append(0x41)
    out.extend(struct.pack('<H', bmp_id))
    out.extend(encode_matrix(20.0, 20.0, xmin, ymin))
    out.append(0)

    bw = BitWriter()
    bw.write_bits(1, 4)
    bw.write_bits(0, 4)
    bw.write_bits(0, 1)
    bw.write_bits(0b00101, 5)
    nb_m = nbits_signed(xmin, ymin)
    bw.write_bits(nb_m, 5)
    bw.write_sbits(xmin, nb_m)
    bw.write_sbits(ymin, nb_m)
    bw.write_bits(1, 1)

    nb_e = nbits_signed(dx, dy, -dx, -dy)
    for edx, edy in [(dx, 0), (0, dy), (-dx, 0), (0, -dy)]:
        bw.write_bits(1, 1)
        bw.write_bits(1, 1)
        bw.write_bits(nb_e - 2, 4)
        bw.write_bits(1, 1)
        bw.write_sbits(edx, nb_e)
        bw.write_sbits(edy, nb_e)

    bw.write_bits(0, 6)
    out.extend(bw.get_bytes())
    return make_tag(2, bytes(out))

def make_sprite_tag(sid, shape_ids, cleanup_depths=None):
    body = bytearray()
    num_frames = len(shape_ids)
    body.extend(struct.pack('<HH', sid, num_frames))
    for i, shp in enumerate(shape_ids):
        if i == 0 and cleanup_depths:
            for d in cleanup_depths:
                body.extend(make_tag(28, struct.pack('<H', d)))
        elif i > 0:
            body.extend(make_tag(28, struct.pack('<H', 1)))
        body.extend(make_tag(26, struct.pack('<BHHB', 0x06, 1, shp, 0)))
        body.extend(make_tag(1, b''))
    body.extend(make_tag(0, b''))
    return make_tag(39, bytes(body))

def make_symbol_class_tag(symbols):
    body = bytearray()
    body.extend(struct.pack('<H', len(symbols)))
    for sid, name in symbols:
        body.extend(struct.pack('<H', sid))
        body.extend(name.encode('latin1') + b'\x00')
    return make_tag(76, bytes(body))

def preprocess_assets(input_dir, processed_dir):
    os.makedirs(processed_dir, exist_ok=True)
    base_pngs = [
        'c-x_arms_norm.png',
        'c-x_arms_norm_rightarm.png',
        'c-x_body_norm.png',
        'c-x_brow.png',
        'c-x_ear_normal.png',
        'c-x_ear_peeled.png',
        'c-x_eye_norm_closed.png',
        'c-x_eye_norm_open.png',
        'c-x_eye_peeled_open.png',
        'c-x_head_norm.png',
        'c-x_head_peeled.png',
        'c-x_legs_norm.png',
        'c-x_mouth_normal_open.png',
        'c-x_mouth_peeled_open.png',
        'c-x_tail_norm.png'
    ]
    for fn in base_pngs:
        src = os.path.join(input_dir, fn)
        dst = os.path.join(processed_dir, fn)
        subprocess.run(['magick', src, '-sample', '50%', dst], check=True)

def build_cx_swf():
    input_dir = 'csp/exported'
    processed_dir = 'csp/processed_1x'
    output_path = 'TerminatrixMod/swfs/cx_parts.swf'
    batch_id = 'cx_parts'

    preprocess_assets(input_dir, processed_dir)

    cleanup_map = {
        'CatHead': [2, 26, 27, 30, 31, 32, 33, 34, 35, 37, 39, 45],
        'CatBody': [2, 21, 22, 25, 26, 28, 30, 32],
        'CatLeg': [2, 21, 22, 25, 26, 28],
        'CatTail': [2, 23, 24, 26],
        'CatEar': [2, 23]
    }

    movieclip_defs = [
        ('CatHead', ['c-x_head_norm.png', 'c-x_head_peeled.png']),
        ('CatBody', ['c-x_body_norm.png']),
        ('CatTail', ['c-x_tail_norm.png']),
        ('CatEar', ['c-x_ear_normal.png', 'c-x_ear_peeled.png']),
        ('CatLeg', ['c-x_legs_norm.png', 'c-x_arms_norm.png', 'c-x_arms_norm_rightarm.png']),
        ('CatEye', ['c-x_eye_norm_open.png', 'c-x_eye_peeled_open.png']),
        ('CatEyeClosed', ['c-x_eye_norm_closed.png', 'c-x_eye_norm_closed.png']),
        ('CatEye_Right', ['c-x_eye_norm_open.png', 'c-x_eye_peeled_open.png']),
        ('CatEyeClosed_Right', ['c-x_eye_norm_closed.png', 'c-x_eye_norm_closed.png']),
        ('CatMouth', ['c-x_mouth_normal_open.png', 'c-x_mouth_peeled_open.png']),
        ('CatMouthOpen', ['c-x_mouth_normal_open.png', 'c-x_mouth_peeled_open.png']),
        ('CatMouthSmile', ['c-x_mouth_normal_open.png', 'c-x_mouth_peeled_open.png']),
        ('CatEyebrow', ['c-x_brow.png'])
    ]

    all_pngs = sorted(list(set(png for _, png_list in movieclip_defs for png in png_list)))

    tags = []
    tags.append(make_tag(69, struct.pack('<I', 0x08)))
    tags.append(make_tag(9, bytes([0, 0, 0])))

    char_id = 1
    png_to_bmp_id = {}
    png_to_shape_id = {}

    for png in all_pngs:
        p = os.path.join(processed_dir, png)
        bmp_tag, w, h = make_bitmap_tag(char_id, p)
        tags.append(bmp_tag)
        png_to_bmp_id[png] = char_id
        char_id += 1

        shp_tag = make_shape_tag(char_id, png_to_bmp_id[png], w, h)
        tags.append(shp_tag)
        png_to_shape_id[png] = char_id
        char_id += 1

    symbol_exports = []
    for target_name, png_list in movieclip_defs:
        sid = char_id
        char_id += 1
        shape_ids = [png_to_shape_id[png] for png in png_list]
        cleanup = cleanup_map.get(target_name)
        sprite_tag = make_sprite_tag(sid, shape_ids, cleanup)
        tags.append(sprite_tag)
        export_name = f'_Append_{target_name}__MCPF__{batch_id}'
        symbol_exports.append((sid, export_name))



    tags.append(make_symbol_class_tag(symbol_exports))
    tags.append(make_tag(1, b''))
    tags.append(make_tag(0, b''))

    payload = bytearray()
    payload.extend(encode_rect(0, 1280 * 20, 0, 720 * 20))
    payload.extend(struct.pack('<HH', 0x1e00, 1))
    for t in tags:
        payload.extend(t)

    uncompressed_len = 8 + len(payload)
    swf_header = b'FWS' + struct.pack('<BI', 10, uncompressed_len)
    final_swf = swf_header + bytes(payload)

    os.makedirs(os.path.dirname(output_path), exist_ok=True)
    with open(output_path, 'wb') as f:
        f.write(final_swf)

    print(f'Wrote {output_path}: {len(final_swf)} bytes, {len(symbol_exports)} symbols exported')

if __name__ == '__main__':
    build_cx_swf()
