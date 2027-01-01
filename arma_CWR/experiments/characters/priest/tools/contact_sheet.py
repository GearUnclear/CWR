"""Contact sheets for the priest review clips and stills (ffmpeg at C:\\ffmpeg\\bin, Pillow).

    python contact_sheet.py <clip.mp4> [--n 12 | --times 0,1.5,4.5] [--cols 4] [--width 480] [--out sheet.jpg]
                            [--squint] [--labels a,b,c] [--title text]
    python contact_sheet.py <folder or *.png ...> [--cols 4] [--width 480] [--out sheet.jpg] [--squint]

A clip: n frames evenly spread from the first to the last frame (or the given times in seconds), each labelled with
its time and frame number (30 fps unless the stream says otherwise). Stills: every png given (or every png in the
folder, sorted), labelled with the file name. --squint adds, under each tile, the squint-test version (greyscale,
blurred to about 1/16 width): the priest must read as a black vertical shape against a lighter band. Default output:
<clip>_sheet.jpg beside the clip, or <folder>\\sheet.jpg.
"""
import argparse
import glob
import io
import os
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps

FF = r'C:\ffmpeg\bin\ffmpeg.exe'
FP = r'C:\ffmpeg\bin\ffprobe.exe'


def probe(mp4):
    r = subprocess.run([FP, '-v', 'error', '-select_streams', 'v:0', '-count_packets', '-show_entries',
                        'stream=r_frame_rate,nb_read_packets,width,height', '-of', 'default=nw=1', mp4],
                       capture_output=True, text=True)
    d = dict(ln.split('=', 1) for ln in r.stdout.split() if '=' in ln)
    num, den = d.get('r_frame_rate', '30/1').split('/')
    fps = float(num) / float(den or 1)
    return fps, int(d.get('nb_read_packets', 0)), int(d.get('width', 0)), int(d.get('height', 0))


def frame_at(mp4, frame, fps):
    """one frame by index (select filter, exact)"""
    r = subprocess.run([FF, '-hide_banner', '-loglevel', 'error', '-i', mp4, '-vf', 'select=eq(n\\,%d)' % frame,
                        '-vsync', '0', '-frames:v', '1', '-f', 'image2pipe', '-vcodec', 'png', '-'],
                       capture_output=True)
    if not r.stdout:
        return None
    return Image.open(io.BytesIO(r.stdout)).convert('RGB')


def font(size):
    for f in (r'C:\Windows\Fonts\consola.ttf', r'C:\Windows\Fonts\arial.ttf'):
        if os.path.exists(f):
            return ImageFont.truetype(f, size)
    return ImageFont.load_default()


def squint(im):
    g = ImageOps.grayscale(im)
    w, h = g.size
    small = g.resize((max(8, w // 16), max(5, h // 16)), Image.BILINEAR).filter(ImageFilter.GaussianBlur(1.2))
    return small.resize((w, h), Image.BILINEAR).convert('RGB')


def build(tiles, cols, width, out, title='', do_squint=False):
    if not tiles:
        print('nothing to put on a sheet')
        return
    w0, h0 = tiles[0][0].size
    tw, th = width, int(round(width * h0 / w0))
    lab = 22
    cell_h = th + lab + (th if do_squint else 0)
    rows = (len(tiles) + cols - 1) // cols
    top = 34 if title else 0
    sheet = Image.new('RGB', (cols * tw + (cols + 1) * 4, top + rows * (cell_h + 4) + 4), (24, 24, 24))
    dr = ImageDraw.Draw(sheet)
    f = font(15)
    if title:
        dr.text((8, 8), title, fill=(235, 235, 235), font=font(18))
    for i, (im, label) in enumerate(tiles):
        r, c = divmod(i, cols)
        x, y = 4 + c * (tw + 4), top + 4 + r * (cell_h + 4)
        t = im.resize((tw, th), Image.LANCZOS)
        sheet.paste(t, (x, y))
        if do_squint:
            sheet.paste(squint(t), (x, y + th))
        dr.text((x + 4, y + cell_h - lab + 3), label, fill=(230, 230, 230), font=f)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    sheet.save(out, quality=90)
    print('sheet:', out, '(%d tiles)' % len(tiles))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src', nargs='+')
    ap.add_argument('--n', type=int, default=12)
    ap.add_argument('--times')
    ap.add_argument('--labels')
    ap.add_argument('--cols', type=int, default=4)
    ap.add_argument('--width', type=int, default=480)
    ap.add_argument('--out')
    ap.add_argument('--title', default='')
    ap.add_argument('--squint', action='store_true')
    a = ap.parse_args()
    labels = a.labels.split(',') if a.labels else None
    if len(a.src) == 1 and a.src[0].lower().endswith('.mp4'):
        mp4 = a.src[0]
        fps, n, w, h = probe(mp4)
        if n <= 0:
            sys.exit('no frames in %s' % mp4)
        if a.times:
            frames = [min(n - 1, int(round(float(t) * fps))) for t in a.times.split(',')]
        else:
            k = max(1, a.n)
            frames = [int(round(i * (n - 1) / (k - 1))) if k > 1 else 0 for i in range(k)]
        tiles = []
        for i, fr in enumerate(frames):
            im = frame_at(mp4, fr, fps)
            if im is None:
                continue
            lab = '%.2f s  f%d' % (fr / fps, fr)
            if labels and i < len(labels):
                lab = labels[i] + '  ' + lab
            tiles.append((im, lab))
        out = a.out or os.path.splitext(mp4)[0] + '_sheet.jpg'
        build(tiles, a.cols, a.width, out, a.title or '%s  (%d frames, %.0f fps, %dx%d)' % (os.path.basename(mp4), n, fps, w, h), a.squint)
        return
    files = []
    for s in a.src:
        if os.path.isdir(s):
            files += sorted(glob.glob(os.path.join(s, '*.png')))
        else:
            files += sorted(glob.glob(s))
    tiles = [(Image.open(p).convert('RGB'), (labels[i] if labels and i < len(labels) else os.path.splitext(os.path.basename(p))[0])) for i, p in enumerate(files)]
    out = a.out or os.path.join(a.src[0] if os.path.isdir(a.src[0]) else os.path.dirname(files[0]), 'sheet.jpg')
    build(tiles, a.cols, a.width, out, a.title, a.squint)


if __name__ == '__main__':
    main()
