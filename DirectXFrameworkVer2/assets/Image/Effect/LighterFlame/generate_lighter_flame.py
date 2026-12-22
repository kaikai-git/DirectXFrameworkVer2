"""固定シード・周期関数で、黒背景のオイルライター炎を再生成する。PIL不要。"""
from pathlib import Path
import argparse
import hashlib
import struct
import zlib
import numpy as np

SEED = 7
WIDTH, HEIGHT, COUNT = 128, 256, 16
BASE_ANCHOR_V = 0.9
ROOT = Path(__file__).resolve().parent


def smoothstep(a, b, value):
    t = np.clip((value - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def png_bytes(rgb):
    """同じ画素から常に同じPNGを作る。時刻や可変メタデータは入れない。"""
    height, width, _ = rgb.shape

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)

    rows = b''.join(b'\0' + row.tobytes() for row in rgb)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>2I5B', width, height, 8, 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def generate_frames():
    rng = np.random.default_rng(SEED)
    phases = rng.uniform(0, np.pi * 2, 5)
    y, x = np.mgrid[0:HEIGHT, 0:WIDTH].astype(np.float64)
    x = (x + 0.5) / WIDTH - 0.5
    h = BASE_ANCHOR_V - (y + 0.5) / HEIGHT
    frames = []
    for index in range(COUNT):
        # 整数周波数だけを使い、最後のコマの次が先頭になる円環上で形状を変える。
        t = index * np.pi * 2 / COUNT
        flame_height = 0.735 + 0.025 * np.sin(t + phases[0]) + 0.012 * np.sin(2 * t + phases[1])
        v = np.clip(h / flame_height, 0, 1)
        bend = (-0.055 * v ** 1.5 + 0.045 * np.sin(t + phases[2]) * v ** 1.5
                + 0.025 * np.sin(2 * t - v * 5 + phases[3]) * v ** 2)
        # 参考画像のように胴をふっくらさせ、芯から立つ細い根元と柔らかな先端を残す。
        radius = (0.035 + 0.36 * np.sin(np.pi * v) ** 0.8) * (1 - 0.52 * v)
        radius *= 1 + 0.055 * np.sin(t + v * 7 + phases[4])
        r = (x - bend) / np.maximum(radius, 0.006)
        envelope = (np.exp(-1.8 * r * r) * smoothstep(-0.004, 0.035, h)
                    * (1 - smoothstep(flame_height - 0.07, flame_height + 0.015, h)))
        soot = 0.92 + 0.08 * np.sin(32 * h + 8 * x + 2 * t + phases[1])
        # 中心は明るい暖色のクリームに寄せ、純白へ塗りつぶさず周囲の橙へなだらかにつなぐ。
        core = np.exp(-2.3 * r * r) * (1 - smoothstep(0.48, 0.72, h)) * smoothstep(0.02, 0.095, h)
        middle = np.exp(-2.5 * r * r) * (1 - smoothstep(0.5, 0.75, h))
        edge_color = np.array([0.52, 0.11, 0.035])
        mid_color = np.array([1.0, 0.65, 0.29])
        core_color = np.array([1.0, 0.93, 0.80])
        color = edge_color + middle[..., None] * (mid_color - edge_color)
        color = color * (1 - core[..., None]) + core[..., None] * core_color
        rgb = color * envelope[..., None] * soot[..., None]
        # 発光のにじみを素材内へ弱く焼き込み、暗い背景で輪郭だけが硬く浮くことを防ぐ。
        glow = (np.exp(-0.65 * r * r) * smoothstep(0.0, 0.07, h)
                * (1 - smoothstep(flame_height - 0.09, flame_height + 0.025, h)))
        rgb += glow[..., None] * np.array([0.09, 0.045, 0.015])
        # ときどき先端の隣に小さな舌が生まれるが、煙や粒子は足さない。
        tongue_strength = 0.5 + 0.5 * np.sin(t + phases[0])
        tongue_x = bend + 0.025 * np.sin(t + phases[3]) + 0.05
        tongue = np.exp(-((x - tongue_x) / 0.025) ** 2 - ((h - flame_height + 0.06) / 0.065) ** 2)
        rgb += tongue[..., None] * np.array([0.22, 0.08, 0.025]) * tongue_strength
        # 芯の直上を暗くし、青紫は根元の小さな領域だけへ弱く入れる。
        dark_gap = 1 - 0.72 * np.exp(-(x / 0.022) ** 2 - ((h - 0.035) / 0.022) ** 2)
        rgb *= dark_gap[..., None]
        blue = np.exp(-(x / 0.023) ** 2 - ((h - 0.009) / 0.011) ** 2)
        rgb += blue[..., None] * np.array([0.024, 0.018, 0.065])
        # 広げた光のにじみを余白の手前で滑らかに消し、切り落とした跡を残さない。
        border_fade = 1 - smoothstep(0.35, 0.435, np.abs(x))
        rgb *= border_fade[..., None]
        # 隣のコマの色をバイリニア補間で拾わないよう、最低8画素は完全な黒にする。
        rgb[:8] = rgb[-8:] = 0
        rgb[:, :8] = rgb[:, -8:] = 0
        frames.append(np.round(np.clip(rgb, 0, 1) * 255).astype(np.uint8))
    return frames


def outputs(preview_path=None):
    frames = generate_frames()
    sheet = np.concatenate([np.concatenate(frames[row * 4:row * 4 + 4], axis=1) for row in range(4)], axis=0)
    files = {ROOT / 'T_LighterFlame_Sheet_001.png': png_bytes(sheet)}
    if preview_path is None:
        return frames, files

    # 確認用画像がゲームのスプライト一覧に混ざらないよう、指定された保存先だけに出力する。
    preview = np.full((HEIGHT + 48, WIDTH * 4 + 80, 3), [7, 10, 15], dtype=np.uint8)
    for column, index in enumerate([0, 4, 8, 12]):
        left = 16 + column * (WIDTH + 16)
        # 実際の既定Brightnessと同じ1.0で暗い背景へ加算する。
        area = preview[24:24 + HEIGHT, left:left + WIDTH]
        area[:] = np.clip(area.astype(float) + frames[index], 0, 255).astype(np.uint8)
    files[preview_path] = png_bytes(preview)
    return frames, files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='ファイルを書き換えず再現性と余白・ループを検証する')
    parser.add_argument('--preview', type=Path, help='確認用画像の保存先。省略時はシートだけを対象にする')
    args = parser.parse_args()
    if args.preview and args.preview.resolve() == (ROOT / 'T_LighterFlame_Sheet_001.png').resolve():
        parser.error('確認用画像にはシートと異なる保存先を指定してください')
    frames, files = outputs(args.preview)
    _, repeat = outputs(args.preview)
    assert files == repeat, '固定シードの再現性が失われています'
    for frame in frames:
        assert not (frame[:8].any() or frame[-8:].any() or frame[:, :8].any() or frame[:, -8:].any())
    diffs = [np.abs(frames[(i + 1) % COUNT].astype(float) - frames[i]).mean() for i in range(COUNT)]
    assert diffs[-1] <= max(diffs[:-1]) * 1.1, 'ループ端に大きな段差があります'
    for path, data in files.items():
        if args.check:
            assert path.read_bytes() == data, f'{path} が再生成結果と異なります'
        else:
            path.write_bytes(data)
        print(path, hashlib.sha256(data).hexdigest())
    print(f'PASS: 512x1024, 16 frames, black margin 8px, deterministic; adjacent MAE {min(diffs):.4f}..{max(diffs):.4f}, loop MAE {diffs[-1]:.4f} / 255')


if __name__ == '__main__':
    main()
