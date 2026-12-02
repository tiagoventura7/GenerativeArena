# Gera folhas de contacto com todos os motores (áudio sintético "drop" a 120 BPM).
# Uso: python3 render.py <saida_motores.png> <saida_funcoes.png>
import subprocess, numpy as np, sys, os
from PIL import Image, ImageDraw

W, H = 480, 270
ENGINES = ["Mist", "Aurora", "Liquid", "Nebula", "Lava", "Silk", "Ocean",
           "Tunnel", "Hex Grid", "Rings", "Polygons", "Triangles", "Starburst", "Truchet",
           "Beams", "Lasers", "Strobe Bars", "Scanner", "Spotlights", "Outlines",
           "Checker Warp", "Stripes", "Dots", "Moire", "Plasma", "Voronoi",
           "Linear Sweep", "Radial Glow", "Conic", "Gradient Blobs",
           "Synth Grid", "Orbs", "Cube Field", "Warp Speed",
           "Spectrum Bars", "Spectrum Ring", "Spectrum Waves", "Pulse Line", "LED VU"]

def run(ps, secs=1.3, audio=1):
    args = ['./testhost', '../build/libGenerativeArena.so', str(W), str(H), str(secs), str(audio), '/tmp/o.rgba'] + [f'{k}={v}' for k, v in ps.items()]
    r = subprocess.run(args, env=dict(os.environ, EGL_PLATFORM='surfaceless'), capture_output=True, text=True)
    if r.returncode:
        print(ps, r.stderr); return None
    a = np.flipud(np.frombuffer(open('/tmp/o.rgba', 'rb').read(), np.uint8).reshape(H, W, 4))
    return Image.fromarray(a.copy(), 'RGBA').convert('RGB')

def sheet(items, out, cols=5):
    tiles = []
    for name, ps, *rest in items:
        im = run(ps, *rest)
        if im is None: continue
        d = ImageDraw.Draw(im); d.rectangle([0, 0, W, 18], fill=(0, 0, 0)); d.text((6, 3), name, fill=(255, 255, 0))
        tiles.append(im)
    rows = (len(tiles) + cols - 1) // cols
    s = Image.new('RGB', (cols * W + (cols + 1) * 6, rows * H + (rows + 1) * 6), (20, 20, 20))
    for i, t in enumerate(tiles): s.paste(t, (6 + (i % cols) * (W + 6), 6 + (i // cols) * (H + 6)))
    s.save(out)

if __name__ == '__main__':
    sheet([(f"{i}: {n}", {0: i, 1: i % 14}) for i, n in enumerate(ENGINES)], sys.argv[1])
    sheet([
        ("Blend: Plasma + Rings (Screen)", {0: 24, 7: 10, 8: 2, 9: 0.7}),
        ("Kaleido 8 (Liquid)", {0: 2, 10: 4, 11: 8, 1: 8}),
        ("Quad mirror (Beams)", {0: 14, 10: 3, 1: 3}),
        ("Custom palette (Mist)", {0: 0, 1: 14}),
        ("Audio meter on", {0: 34, 45: 1}),
        ("Silence (Spectrum Ring)", {0: 35, 45: 1}, 1.3, 0),
        ("Breakdown pad (Mist)", {0: 0, 45: 1}, 1.3, 2),
        ("Autopilot 4 bars + scope all", {50: 1, 52: 0}, 2.5),
        ("Detail 1 + Anti-alias (Hex)", {0: 8, 4: 1, 54: 1}),
        ("Scale 0.5, Rotate (Voronoi)", {0: 25, 3: 0.5, 6: 0.6}),
    ], sys.argv[2])
