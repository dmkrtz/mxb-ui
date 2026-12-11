# Flags suspicious frames of a dupcap recording (frames scaled to 1/4):
#   BLACK scene - the game's 3D picture is missing; NO MENU - game scene shown but no menu in the menu column
#   (calibrated on the main menu: with menu the column's standard deviation is > 50, without about 15-28).
# Recordings of the game start (folder name with "start") are checked from the end of the splash on.
# usage: python frame-check.py <dir>
import sys, os, csv
from PIL import Image, ImageStat

d = sys.argv[1]
rows = [r for r in csv.DictReader(open(os.path.join(d, 'frames.csv'))) if r['saved'] == '1']
phase = 0 if 'start' in os.path.basename(os.path.normpath(d)) else 2
n = bad = 0
for r in rows:
    im = Image.open(os.path.join(d, r['file'])).convert('L')
    w, h = im.size
    scene = ImageStat.Stat(im.crop((w // 3, h // 4, w - 10, h - 20))).mean[0]
    if phase == 0:            # Steam window etc. before the splash
        if scene < 25: phase = 1
        continue
    if phase == 1:            # splash (black with the PiBoSo logo)
        if scene < 25: continue
        phase = 2
    n += 1
    menu = ImageStat.Stat(im.crop((int(w * .10), int(h * .28), int(w * .21), int(h * .85)))).stddev[0]
    flags = []
    if scene < 25: flags.append('BLACK scene')
    elif menu < 30: flags.append('NO MENU (sd %.1f)' % menu)
    if flags:
        bad += 1
        print('%8.0f ms %s  %s' % (float(r['ms']), r['file'], ', '.join(flags)))
print('%d game frames checked, %d flagged' % (n, bad))
