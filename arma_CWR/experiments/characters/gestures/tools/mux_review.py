"""Lays the cold-open voice lines (and the thuds) under a silent review clip, on the script's times.

    python mux_review.py <clip.mp4> <video second of the clip's first frame> [--out <mp4>]

Times are the cold open's video seconds (preprod\\coldopen\\timing.json); the clip's frame 0 is video second s0.
Writes <clip>_vo.mp4 (AAC 48 kHz). Review copies only: the edit lays its own audio.
"""
import argparse
import os
import subprocess

FF = r'C:\ffmpeg\bin\ffmpeg.exe'
CO = r'D:\Arma_CWA\tmp\trailer-bonfire\preprod\coldopen'
EVENTS = [
    (1.85, r'ref\ref_chicken_cluck02_stock.wav', 0.0),
    (2.42, r'voices\picked\co_a_jockey.wav', 0.0),
    (5.05, r'voices\picked\co_b_shutup.wav', 0.0),
    (7.40, r'ref\ref_kaiju_thud_far_KJ_StepFar_round2.wav', -6.0),
    (9.00, r'ref\ref_kaiju_thud_far_KJ_StepFar_round2.wav', -3.0),
    (10.10, r'ref\ref_kaiju_thud_far_KJ_StepFar_round2.wav', -1.0),
    (10.90, r'ref\ref_kaiju_thud_far_KJ_StepFar_round2.wav', 0.0),
    (11.52, r'voices\picked\co_a_scream.wav', 0.0),
    (11.70, r'voices\picked\co_b_yelp.wav', 0.0),
    (12.40, r'voices\picked\co_b_go.wav', 0.0),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('clip')
    ap.add_argument('s0', type=float)
    ap.add_argument('--out')
    a = ap.parse_args()
    dur = float(subprocess.run([r'C:\ffmpeg\bin\ffprobe.exe', '-v', 'error', '-show_entries', 'format=duration', '-of',
                                'default=nk=1:nw=1', a.clip], capture_output=True, text=True).stdout.strip())
    ins, filt, labels = ['-i', a.clip], [], []
    k = 1
    for t, f, gain in EVENTS:
        d = t - a.s0
        path = os.path.join(CO, f)
        if d < -0.2 or d > dur or not os.path.exists(path):
            continue
        ins += ['-i', path]
        ms = max(0, int(round(d * 1000)))
        filt.append('[%d:a]aresample=48000,aformat=channel_layouts=stereo,volume=%gdB,adelay=%d|%d[a%d]' % (k, gain, ms, ms, k))
        labels.append('[a%d]' % k)
        k += 1
    out = a.out or os.path.splitext(a.clip)[0] + '_vo.mp4'
    if not labels:
        print('no events inside the clip')
        return
    filt.append('%samix=inputs=%d:normalize=0,atrim=0:%g[aout]' % (''.join(labels), len(labels), dur))
    subprocess.run([FF, '-hide_banner', '-loglevel', 'error', '-y'] + ins +
                   ['-filter_complex', ';'.join(filt), '-map', '0:v', '-map', '[aout]', '-c:v', 'copy', '-c:a', 'aac',
                    '-b:a', '192k', '-shortest', out], check=True)
    print(out)


if __name__ == '__main__':
    main()
