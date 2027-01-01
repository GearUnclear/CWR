"""Encodes the triRecord dumps of one priest run to H.264 and deletes the dumps (raws are never kept).
(udgest copy of the priest build's encode_priest.py; copied from the hen build's encode_hen.py, read only there.)

    python encode_priest.py <run folder> [--fps 30] [--crf 18] [--head 0]

Every <clip>.raw (raw RGB24, rows bottom-up, from triRecord mode 0) with its <clip>.raw.txt sidecar under the run
folder becomes <clip>.mp4 beside it (libx264 crf 18, yuv420p, no audio, vflip). --head N cuts the first N frames
(the promo recipe holds 15 on the first pose); the default keeps every frame so a video frame index equals the
frames since the take was armed (PL_ARMF), which the phase checks rely on. The dump is deleted once the mp4 reads
back with the right frame count; on a mismatch both stay and the line says so. A dump whose sidecar is missing
(recording unfinished) is deleted too, with a line, so raws never pile up.
"""
import argparse
import glob
import os
import subprocess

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


def low_priority():
    try:
        import ctypes
        k = ctypes.windll.kernel32
        k.SetPriorityClass(k.GetCurrentProcess(), 0x40)
    except Exception:
        pass


def main():
    low_priority()
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('--fps', type=int, default=30)
    ap.add_argument('--crf', type=int, default=18)
    ap.add_argument('--head', type=int, default=0)
    ap.add_argument('--final', action='store_true', help='the game is done: a dump without a sidecar is dead, delete it')
    a = ap.parse_args()
    raws = [a.src] if a.src.endswith('.raw') else sorted(glob.glob(os.path.join(a.src, '**', '*.raw'), recursive=True))
    for raw in raws:
        if not os.path.exists(raw + '.txt'):
            # still recording (the sidecar is written last) or a dead take: --final deletes, otherwise skip
            if a.final:
                print('no sidecar (recording unfinished), deleted:', raw)
                os.remove(raw)
            else:
                print('no sidecar yet, skipped:', raw)
            continue
        w, h, n = sidecar(raw)
        size = os.path.getsize(raw)
        if size != w * h * 3 * n:
            # a short dump (the take stopped early): encode what is there
            n = size // (w * h * 3)
            print('size mismatch, encoding %d whole frames: %s' % (n, raw))
        out = os.path.splitext(raw)[0] + '.mp4'
        head = a.head if n > a.head + 30 else 0
        vf = 'vflip' + (',trim=start_frame=%d,setpts=PTS-STARTPTS' % head if head else '')
        subprocess.run([FF, '-hide_banner', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24',
                        '-s', '%dx%d' % (w, h), '-framerate', str(a.fps), '-i', raw, '-frames:v', str(n), '-vf', vf,
                        '-an', '-c:v', 'libx264', '-preset', 'medium', '-crf', str(a.crf), '-pix_fmt', 'yuv420p',
                        '-movflags', '+faststart', out], check=True)
        got = count_frames(out)
        ok = got == n - head
        print('%s: %d frames %dx%d (head %d cut) -> %s (read back %d)%s' % (
            os.path.basename(raw), n, w, h, head, out, got, '' if ok else ' MISMATCH, dump kept'))
        if ok:
            os.remove(raw)
            os.remove(raw + '.txt')


if __name__ == '__main__':
    main()
