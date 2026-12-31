"""Exports a priest_review run to the review folder: the two takes trimmed to the take clock, contact sheets, stills.

    python review_export.py <run folder> [--dest D:\\Arma_CWA_worktrees\\kaiju-notes\\priest\\review] [--head 15]
                            [--prefix priest_review] [--tag r1]

For each <prefix>_<view>.mp4 under the run folder (encoded by encode_priest.py with every frame kept): the first
--head frames (the held first pose before the take clock starts) are cut, re-encoded with libx264 crf 18 at 30 fps
(1x real time, nothing else changed) to <dest>\\<prefix>_<view>[_<tag>].mp4, and a contact sheet of the key phases
(squint row included) goes beside it. The rv_* phase stills are copied to <dest>\\stills[_<tag>]\\ with a sheet
(squint row included). Prints the paths.
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import contact_sheet as CS  # noqa: E402

FF = r'C:\ffmpeg\bin\ffmpeg.exe'
# the take clock (s): Stand, Raise 1.5, Orans, Cry 5.44, Orans, Slump 9.64, Slumped (gen_priest_tests.py SEQ)
PHASES = [(0.5, 'stand'), (2.6, 'raise mid'), (4.9, 'orans'), (6.7, 'cry peak'), (8.9, 'orans after'),
          (9.9, 'slump start'), (11.3, 'slump mid'), (13.4, 'slumped'), (15.9, 'end')]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('run')
    ap.add_argument('--dest', default=r'D:\Arma_CWA_worktrees\kaiju-notes\priest\review')
    ap.add_argument('--head', type=int, default=15)
    ap.add_argument('--prefix', default='priest_review')
    ap.add_argument('--tag', default='')
    a = ap.parse_args()
    os.makedirs(a.dest, exist_ok=True)
    sfx = ('_' + a.tag) if a.tag else ''
    clips = sorted(glob.glob(os.path.join(a.run, '**', a.prefix + '_*.mp4'), recursive=True))
    if not clips:
        print('no %s_*.mp4 under %s' % (a.prefix, a.run))
    for c in clips:
        base = os.path.splitext(os.path.basename(c))[0]
        out = os.path.join(a.dest, base + sfx + '.mp4')
        subprocess.run([FF, '-hide_banner', '-loglevel', 'error', '-y', '-i', c, '-vf',
                        'trim=start_frame=%d,setpts=PTS-STARTPTS' % a.head, '-an', '-c:v', 'libx264', '-preset', 'medium',
                        '-crf', '18', '-pix_fmt', 'yuv420p', '-r', '30', '-movflags', '+faststart', out], check=True)
        fps, n, w, h = CS.probe(out)
        print('clip: %s (%d frames, %.2f s, %dx%d, %.0f fps)' % (out, n, n / fps if fps else 0, w, h, fps))
        tiles = []
        for t, lab in PHASES:
            fr = min(n - 1, int(round(t * fps)))
            im = CS.frame_at(out, fr, fps)
            if im is not None:
                tiles.append((im, '%s  %.2f s' % (lab, fr / fps)))
        CS.build(tiles, 3, 560, os.path.join(a.dest, base + sfx + '_sheet.jpg'),
                 '%s  (1x, %d frames, %dx%d; lower rows: squint test)' % (os.path.basename(out), n, w, h), True)
    stills = sorted(glob.glob(os.path.join(a.run, '**', '*_rv_*.png'), recursive=True))
    if stills:
        sd = os.path.join(a.dest, 'stills' + sfx)
        os.makedirs(sd, exist_ok=True)
        for p in stills:
            shutil.copy2(p, os.path.join(sd, os.path.basename(p)))
        CS.build([(CS.Image.open(p).convert('RGB'), os.path.splitext(os.path.basename(p))[0]) for p in stills], 4, 440,
                 os.path.join(a.dest, 'stills%s_sheet.jpg' % sfx), 'priest review phase stills (lower rows: squint test)', True)
        print('stills: %s (%d)' % (sd, len(stills)))


if __name__ == '__main__':
    main()
