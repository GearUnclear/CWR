"""Joins the shots of a hen_review run into one review clip with a small label per shot, plus a contact sheet.

    python make_review.py <run folder> [--out D:/Arma_CWA_worktrees/kaiju-notes/hen/review] [--tag v1]

Reads tests/hen_review.shots.json for the order and notes. Every shot plays at 1x, uncut. Writes
<out>/hen-review-<tag>.mp4 (1600x900 H.264, 30 fps), <out>/hen-review-<tag>-sheet.jpg (4 frames per shot) and
<out>/frames-<tag>/<shot>_<k>.jpg (the frames the sheet and the review panel use).
"""
import argparse
import glob
import json
import os
import subprocess

from PIL import Image, ImageDraw, ImageFont

FF = r'C:\ffmpeg\bin\ffmpeg.exe'
HERE = os.path.dirname(os.path.abspath(__file__))
SHOTS = os.path.join(HERE, '..', 'tests', 'hen_review.shots.json')
FONT = r'C:\Windows\Fonts\arial.ttf'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('run')
    ap.add_argument('--out', default=r'D:\Arma_CWA_worktrees\kaiju-notes\hen\review')
    ap.add_argument('--tag', default='v1')
    a = ap.parse_args()
    spec = json.load(open(SHOTS))
    mp4s = {os.path.splitext(os.path.basename(p))[0]: p for p in glob.glob(os.path.join(a.run, '**', '*.mp4'), recursive=True)}
    os.makedirs(a.out, exist_ok=True)
    fdir = os.path.join(a.out, 'frames-' + a.tag)
    os.makedirs(fdir, exist_ok=True)
    parts = []
    sheet_rows = []
    for k, s in enumerate(spec['shots']):
        src = mp4s.get(s['name'])
        if not src:
            print('missing shot', s['name'])
            continue
        lab = os.path.join(a.out, '_lab_%02d.mp4' % k)
        text = '%s  (%s)' % (s['name'], s['note'])
        text = text.replace(':', ' -').replace("'", '')
        vf = ("drawtext=fontfile='C\\:/Windows/Fonts/arial.ttf':text='%s':x=16:y=h-34:fontsize=20:fontcolor=white@0.85:"
              "box=1:boxcolor=black@0.45:boxborderw=6" % text)
        subprocess.run([FF, '-y', '-loglevel', 'error', '-i', src, '-vf', vf, '-c:v', 'libx264', '-crf', '18',
                        '-pix_fmt', 'yuv420p', '-r', '30', lab], check=True)
        parts.append(lab)
        # four frames per shot for the sheet and the panel
        dur = s['seconds']
        row = []
        for j, f in enumerate((0.12, 0.38, 0.62, 0.88)):
            jp = os.path.join(fdir, '%s_%d.jpg' % (s['name'], j))
            subprocess.run([FF, '-y', '-loglevel', 'error', '-ss', '%.3f' % (dur * f), '-i', src, '-frames:v', '1',
                            '-q:v', '3', jp], check=True)
            row.append(jp)
        sheet_rows.append((s['name'], row))
    lst = os.path.join(a.out, '_list.txt')
    with open(lst, 'w') as f:
        for p in parts:
            f.write("file '%s'\n" % p.replace('\\', '/'))
    out = os.path.join(a.out, 'hen-review-%s.mp4' % a.tag)
    subprocess.run([FF, '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', lst, '-c', 'copy', out], check=True)
    for p in parts:
        os.remove(p)
    os.remove(lst)
    # sheet
    tw = 400
    th = 225
    font = ImageFont.truetype(FONT, 16)
    sheet = Image.new('RGB', (tw * 4, (th + 22) * len(sheet_rows)), (16, 16, 16))
    d = ImageDraw.Draw(sheet)
    for r, (name, row) in enumerate(sheet_rows):
        y = r * (th + 22)
        d.text((6, y + 3), name, fill=(240, 220, 120), font=font)
        for c, jp in enumerate(row):
            sheet.paste(Image.open(jp).resize((tw, th)), (c * tw, y + 22))
    sp = os.path.join(a.out, 'hen-review-%s-sheet.jpg' % a.tag)
    sheet.save(sp, quality=90)
    print('review', out)
    print('sheet', sp)


if __name__ == '__main__':
    main()
