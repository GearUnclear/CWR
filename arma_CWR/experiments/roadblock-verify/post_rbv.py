"""Post-processes one roadblock-verify run: raw dumps to 1x mp4s (then deletes the raws), contact sheets, the
probe log as CSV, the stills, and a measured track of the bar's real post from the overhead take.

    py -3.13 post_rbv.py <tri run folder> <out folder> <prefix> [--head 15] [--keep]

Writes into <out folder>: <prefix>_side_1x.mp4, <prefix>_top_1x.mp4, *_contact.jpg, <prefix>_probe.csv,
<prefix>_rbv_lines.txt, <prefix>_<still>.png.
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys

FF = r'C:\ffmpeg\bin\ffmpeg.exe'
FP = r'C:\ffmpeg\bin\ffprobe.exe'


def sidecar(raw):
    with open(raw + '.txt', encoding='utf-8') as f:
        first = f.readline().split()
    hdr = dict(kv.split('=', 1) for kv in first if '=' in kv)
    return int(hdr['w']), int(hdr['h']), int(hdr['frames'])


def count_frames(mp4):
    r = subprocess.run([FP, '-v', 'error', '-count_frames', '-select_streams', 'v:0', '-show_entries',
                        'stream=nb_read_frames', '-of', 'default=nk=1:nw=1', mp4], capture_output=True, text=True)
    try:
        return int(r.stdout.strip())
    except ValueError:
        return -1


def contact(mp4, out, title):
    from PIL import Image, ImageDraw, ImageFont
    tmp = out + '.d'
    os.makedirs(tmp, exist_ok=True)
    subprocess.run([FF, '-v', 'error', '-y', '-i', mp4, '-vf', 'fps=2,scale=640:-2', os.path.join(tmp, 'f%03d.png')],
                   check=True)
    fs = sorted(glob.glob(os.path.join(tmp, 'f*.png')))
    font = ImageFont.truetype('C:/Windows/Fonts/consola.ttf', 20)
    ims = []
    for i, f in enumerate(fs):
        im = Image.open(f).convert('RGB')
        d = ImageDraw.Draw(im)
        d.rectangle([0, 0, 92, 24], fill=(0, 0, 0))
        d.text((4, 2), '%.1f s' % (i * 0.5), fill=(255, 255, 0), font=font)
        ims.append(im)
    cols = 5
    w, h = ims[0].size
    rows = (len(ims) + cols - 1) // cols
    sheet = Image.new('RGB', (cols * w, rows * h + 34), (16, 16, 16))
    ImageDraw.Draw(sheet).text((8, 6), title, fill=(255, 255, 255), font=font)
    for i, im in enumerate(ims):
        sheet.paste(im, ((i % cols) * w, 34 + (i // cols) * h))
    sheet.save(out, quality=88)
    shutil.rmtree(tmp, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('run')
    ap.add_argument('out')
    ap.add_argument('prefix')
    ap.add_argument('--head', type=int, default=15)
    ap.add_argument('--keep', action='store_true')
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    for raw in sorted(glob.glob(os.path.join(a.run, '**', '*.raw'), recursive=True)):
        w, h, n = sidecar(raw)
        take = os.path.basename(raw)[:-4].replace('rbv_', '')
        mp4 = os.path.join(a.out, '%s_%s_1x.mp4' % (a.prefix, take))
        cmd = [FF, '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '%dx%d' % (w, h), '-r', '30',
               '-i', raw, '-vf', 'vflip,select=gte(n\\,%d),setpts=N/30/TB' % a.head, '-r', '30', '-c:v', 'libx264',
               '-crf', '18', '-preset', 'medium', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', mp4]
        subprocess.run(cmd, check=True)
        got = count_frames(mp4)
        print('%s: %d frames %dx%d -> %s (read back %d)' % (raw, n, w, h, mp4, got))
        contact(mp4, mp4.replace('_1x.mp4', '_contact.jpg'),
                '%s %s: 1x take, 2 frames a second (time from the first moving frame)' % (a.prefix, take))
        if got == n - a.head and not a.keep:
            os.remove(raw)
            if os.path.exists(raw + '.txt'):
                os.remove(raw + '.txt')
            print('  deleted raw')
        elif not a.keep:
            print('  KEPT raw: frame count mismatch')
    for png in glob.glob(os.path.join(a.run, '**', '*.png'), recursive=True):
        base = re.sub(r'^\d+_', '', os.path.basename(png))
        shutil.copy(png, os.path.join(a.out, '%s_%s' % (a.prefix, base)))
    for bmp in glob.glob(os.path.join(a.run, '**', '*.bmp'), recursive=True):
        os.remove(bmp)
    logs = glob.glob(os.path.join(a.run, '**', 'game_stdout.log'), recursive=True)
    rbp, rbv = [], []
    for lg in logs:
        for line in open(lg, encoding='utf-8', errors='replace'):
            m = re.search(r'"(RBP\|[^"]*)"', line)
            if m:
                rbp.append(m.group(1))
            m = re.search(r'"((?:RBV|PROMO) [^"]*)"', line)
            if m:
                rbv.append(m.group(1))
    num = r'-?[\d.e+-]+'
    with open(os.path.join(a.out, '%s_probe.csv' % a.prefix), 'w', newline='\n') as f:
        f.write('take,t,engine_frame,clip_frame,bar_x,bar_y,bar_z,bar_asl_x,bar_asl_y,bar_asl_z,bar_dir,'
                'assumed_hinge_x,assumed_hinge_y,rbP_x,rbP_y,u1_x,u1_y,u1_z,u0_x,u0_y,u0_z,cam_x,cam_y,cam_z,'
                'cam_asl_x,cam_asl_y,cam_asl_z\n')
        for r in rbp:
            p = r.split('|')
            vals = [p[1], p[2], p[3], '%.0f' % float(p[13])]
            for fld in (p[4], p[5]):
                vals += re.findall(num, fld)[:3]
            vals.append(p[6])
            vals += re.findall(num, p[7])[:2]
            vals += re.findall(num, p[8])[:2]
            for fld in (p[9], p[10], p[11], p[12]):
                vals += re.findall(num, fld)[:3]
            vals.append(p[14] if len(p) > 14 else '')
            f.write(','.join(vals) + '\n')
    with open(os.path.join(a.out, '%s_rbv_lines.txt' % a.prefix), 'w', newline='\n') as f:
        f.write('\n'.join(rbv) + '\n')
    print('probe rows %d, RBV/PROMO lines %d' % (len(rbp), len(rbv)))


if __name__ == '__main__':
    sys.exit(main())
