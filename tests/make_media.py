# Gera as imagens e GIFs da descrição (README / Release) com o host headless.
# Uso: cd tests && python3 make_media.py
import os, glob, shutil, subprocess, numpy as np
from PIL import Image, ImageDraw

OUT = '../docs'
LIB = '../build/libGenerativeArena.so'
ENV = dict(os.environ, EGL_PLATFORM='surfaceless')

def run(w, h, secs, audio, ps, frames=False):
    d = '/tmp/ga_frames'
    shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    env = dict(ENV, FRAME_DIR=d) if frames else ENV
    args = ['./testhost', LIB, str(w), str(h), str(secs), str(audio), '/tmp/ga.rgba'] + [f'{k}={v}' for k, v in ps.items()]
    subprocess.run(args, env=env, check=True, capture_output=True)
    load = lambda p: Image.fromarray(np.flipud(np.frombuffer(open(p, 'rb').read(), np.uint8).reshape(h, w, 4)).copy(), 'RGBA').convert('RGB')
    if frames:
        return [load(p) for p in sorted(glob.glob(d + '/*.rgba'))]
    return load('/tmp/ga.rgba')

def label(im, text, size=1):
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 8 + 7 * len(text), 18], fill=(0, 0, 0))
    d.text((5, 3), text, fill=(255, 255, 255))
    return im

def save_gif(frames, path, ms=67):
    pal = [f.convert('P', palette=Image.ADAPTIVE, colors=96) for f in frames]
    pal[0].save(path, save_all=True, append_images=pal[1:], duration=ms, loop=0, optimize=True)
    print(path, os.path.getsize(path) // 1024, 'KB', len(frames), 'frames')

# 1) Banner ultrawide
hero = run(1920, 480, 1.6, 1, {0: 14, 1: 0, 7: 37, 8: 2, 9: 0.8, 17: 0.4})
hero.save(f'{OUT}/hero.png'); print('hero')

# 2) Reação ao áudio: 4 motores lado a lado, com o medidor ligado
W, H = 400, 225
engs = [(35, 'Spectrum Ring', 8), (9, 'Rings', 0), (12, 'Starburst', 9), (38, 'LED VU', 11)]
clips = [[label(f, n) for f in run(W, H, 2.6, 1, {0: e, 1: p, 45: 1}, frames=True)] for e, n, p in engs]
n = min(len(c) for c in clips)
grid = []
for i in range(n):
    g = Image.new('RGB', (2 * W + 6, 2 * H + 6), (15, 15, 15))
    for k, c in enumerate(clips):
        g.paste(c[i], ((k % 2) * (W + 6), (k // 2) * (H + 6)))
    grid.append(g)
save_gif(grid, f'{OUT}/audio-reactive.gif')

# 3) Showreel: vários motores, 1 s cada
reel = []
for e, p, name in [(0, 0, 'Mist'), (1, 2, 'Aurora'), (2, 9, 'Liquid'), (14, 0, 'Beams'), (15, 8, 'Lasers'),
                   (8, 3, 'Hex Grid'), (25, 6, 'Voronoi'), (30, 9, 'Synth Grid'), (31, 1, 'Orbs'), (33, 4, 'Warp Speed'),
                   (36, 13, 'Spectrum Waves'), (24, 11, 'Plasma + Kaleido')]:
    ps = {0: e, 1: p}
    if name.endswith('Kaleido'): ps.update({10: 4, 11: 8})
    fr = run(480, 270, 1.1, 1, ps, frames=True)
    reel += [label(f, name) for f in fr[-12:]]
save_gif(reel, f'{OUT}/showreel.gif')

# 4) Dinâmica: o mesmo motor num breakdown e num drop (sequência drop -> breakdown -> drop)
fr = run(480, 270, 20.0, 3, {0: 2, 1: 9, 45: 1}, frames=True)
bd, dr = fr[int(15.5 * 15)], fr[-1]
d = Image.new('RGB', (480 * 2 + 6, 270), (15, 15, 15))
d.paste(label(bd, 'Breakdown: calmer, darker'), (0, 0)); d.paste(label(dr, 'Drop: faster, brighter'), (486, 0))
d.save(f'{OUT}/dynamics.png'); print('dynamics')
