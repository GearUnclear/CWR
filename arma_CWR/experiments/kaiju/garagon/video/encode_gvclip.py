"""[garagon] Encodes the review clip from a gv_clip run's stepped frames, checks the clock, and makes the
review sheets (video lane).

    python encode_gvclip.py <run folder> [--first K] [--last K] [--out mp4] [--sheets dir]
    python encode_gvclip.py <run folder> --check        # only parse the log and report the clock and events

The game log has one GVF line per frame: GVF <k> <game time> <pos> <dir> <state> <phase> <move> <beam phase>
<charge> <fins>. Every step between frames must be 1/30 s of game time (checked; the run is refused
otherwise), so the mp4 at 30 fps is real time: its duration equals the game time it covers. Output: the
mp4 (libx264, crf 16, yuv420p, 30 fps, the capture's full size), <name>.frames.json (per-frame log),
sheets of frames 1 s apart and dense strips. Frames are left where they are (delete them by hand after
judging the clip).
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys

from PIL import Image, ImageDraw

FF = r'C:\ffmpeg\bin\ffmpeg.exe'
FP = r'C:\ffmpeg\bin\ffprobe.exe'
STEP = 1.0 / 30.0   # nominal; the measured step is used (clip1: exactly 0.033 s, so 1x is 1000/33 fps)


def parse(log):
    fr = {}
    ev = []
    pat = re.compile(r'GVF (\d+) ([\d.e+-]+) \[([^\]]*)\] ([\d.e+-]+) (\S*) (\S*) (\S*) (\S*) ([\d.e+-]+) \[([^\]]*)\]')
    for line in open(log, encoding='utf-8', errors='replace'):
        m = pat.search(line)
        if m:
            fr[int(m.group(1))] = dict(t=float(m.group(2)), pos=[float(v) for v in m.group(3).split(',')], dir=float(m.group(4)),
                                       state=m.group(5).strip('"'), phase=m.group(6).strip('"'), move=m.group(7).strip('"'),
                                       beam=m.group(8).strip('"'), charge=float(m.group(9)),
                                       fins=[float(v) for v in m.group(10).split(',') if v.strip()])
            continue
        if 'GV order' in line or 'GV under way' in line or 'GV start' in line or 'GV end' in line or 'KJBRAIN' in line or 'fins' in line.lower() and 'wave' in line.lower():
            ev.append(line.strip()[-400:])
    return fr, ev


def frames_of(run):
    out = {}
    for p in glob.glob(os.path.join(run, '**', '*_f[0-9][0-9][0-9][0-9].png'), recursive=True):
        k = int(re.search(r'_f(\d{4})\.png$', p).group(1))
        out[k] = p
    return out


def sheet(paths, labels, cols, w, out):
    if not paths:
        return
    im0 = Image.open(paths[0])
    h = int(w * im0.height / im0.width)
    rows = (len(paths) + cols - 1) // cols
    S = Image.new('RGB', (cols * w, rows * (h + 18)), (0, 0, 0))
    d = ImageDraw.Draw(S)
    for i, (p, lab) in enumerate(zip(paths, labels)):
        im = Image.open(p).convert('RGB').resize((w, h))
        x, y = (i % cols) * w, (i // cols) * (h + 18)
        S.paste(im, (x, y + 18))
        d.text((x + 4, y + 3), lab, fill=(255, 255, 0))
    S.save(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('run')
    ap.add_argument('--first', type=int, default=0)
    ap.add_argument('--last', type=int, default=-1)
    ap.add_argument('--out', default=r'D:\Arma_CWA_worktrees\kaiju-notes\garagon\review\garagon-review-v2.mp4')
    ap.add_argument('--sheets', default=r'D:\Arma_CWA_worktrees\kaiju-notes\garagon\video\review_sheets_v2')
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    logs = glob.glob(os.path.join(a.run, '**', 'game_stdout.log'), recursive=True)
    if not logs:
        sys.exit('no game_stdout.log in ' + a.run)
    fr, ev = parse(logs[0])
    files = frames_of(a.run)
    ks = sorted(fr)
    print('frames logged %d, frame files %d' % (len(ks), len(files)))
    for e in ev:
        if 'GV ' in e or 'beam' in e or 'order' in e:
            print('  ' + e[-300:])
    if not ks:
        sys.exit('no GVF lines')
    last = a.last if a.last >= 0 else ks[-1]
    sel = [k for k in ks if a.first <= k <= last]
    from fractions import Fraction
    dts = sorted(fr[k1]['t'] - fr[k0]['t'] for k0, k1 in zip(sel, sel[1:]) if k1 == k0 + 1)
    step = (fr[sel[-1]]['t'] - fr[sel[0]]['t']) / (len(sel) - 1)
    rate = Fraction(1 / step).limit_denominator(1000)
    print('measured step %.6f s (median %.6f), 1x frame rate %s = %.4f fps' % (step, dts[len(dts) // 2], rate, float(rate)))
    if abs(step - STEP) > 0.001:
        sys.exit('REFUSED: the step is not about 1/30 s')
    bad = []
    for k0, k1 in zip(sel, sel[1:]):
        if k1 != k0 + 1:
            bad.append((k0, k1, 'gap'))
            continue
        dt = fr[k1]['t'] - fr[k0]['t']
        if abs(dt - step) > 0.0006:
            bad.append((k0, k1, round(dt, 4)))
    span = fr[sel[-1]]['t'] - fr[sel[0]]['t'] + step
    print('frames %d..%d: %d frames, game time %.3f s (first %.3f last %.3f), clip %.3f s at %s fps; bad steps %d %s'
          % (sel[0], sel[-1], len(sel), span, fr[sel[0]]['t'], fr[sel[-1]]['t'], len(sel) / float(rate), rate, len(bad), bad[:10]))
    # where things happen
    prev = None
    for k in ks:
        f = fr[k]
        key = (f['state'], f['phase'], f['move'], f['beam'])
        if key != prev:
            print('  k %4d t %8.3f x %8.2f dir %6.2f state %-6s phase %-9s move %-14s beam %-6s charge %.2f fins %s'
                  % (k, f['t'], f['pos'][0], f['dir'], f['state'], f['phase'], f['move'], f['beam'], f['charge'],
                     [round(v, 2) for v in f['fins']]))
            prev = key
    if a.check:
        return
    if bad:
        sys.exit('REFUSED: the clock is not 1/30 s a frame in the chosen range')
    missing = [k for k in sel if k not in files]
    if missing:
        sys.exit('missing frame files: %s' % missing[:20])
    tmp = os.path.join(a.run, '_seq')
    if os.path.isdir(tmp):
        shutil.rmtree(tmp)
    os.makedirs(tmp)
    for i, k in enumerate(sel):
        os.link(files[k], os.path.join(tmp, 's%05d.png' % i))
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    subprocess.check_call([FF, '-y', '-loglevel', 'error', '-framerate', str(rate), '-i', os.path.join(tmp, 's%05d.png'),
                           '-c:v', 'libx264', '-preset', 'slow', '-crf', '16', '-pix_fmt', 'yuv420p', '-r', str(rate),
                           '-movflags', '+faststart', a.out])
    shutil.rmtree(tmp)
    pr = subprocess.check_output([FP, '-v', 'error', '-count_frames', '-select_streams', 'v:0', '-show_entries',
                                  'stream=width,height,r_frame_rate,nb_read_frames,duration', '-of', 'json', a.out])
    info = json.loads(pr)['streams'][0]
    print('mp4 %s: %s' % (a.out, info))
    if int(info['nb_read_frames']) != len(sel):
        sys.exit('frame count mismatch')
    meta = os.path.splitext(a.out)[0] + '.frames.json'
    with open(meta, 'w') as f:
        json.dump(dict(run=a.run, step=step, fps=str(rate), first=sel[0], last=sel[-1], game_time_first=fr[sel[0]]['t'], game_time_span=span,
                       frames=[dict(i=i, k=k, **fr[k]) for i, k in enumerate(sel)]), f, indent=0)
    # review sheets: one frame a second, and the clip's own seconds as labels
    os.makedirs(a.sheets, exist_ok=True)
    one = sel[::int(round(float(rate)))]
    sheet([files[k] for k in one], ['%.0f s  %s %s' % (i, fr[k]['move'], fr[k]['beam']) for i, k in zip(range(len(one)), one)], 6, 480,
          os.path.join(a.sheets, 'clip_1s.png'))
    print('sheets in', a.sheets)


if __name__ == '__main__':
    main()
