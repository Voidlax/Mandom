# cuts what he says out of one long clean recording: python lines.py recording.wav segments.json out
import sys, json, wave, os, numpy as np
from scipy.signal import butter, sosfilt
R = 48000
src, segs, out = sys.argv[1:4]
w = wave.open(src); ch = w.getnchannels(); assert w.getframerate() == R
a = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, ch).mean(1) / 32768
S = json.load(open(segs)); S = [s if isinstance(s, list) else [s['a'], s['b']] for s in S]
LINES = [('welcome',29,30),('ahead',52,53),('ringo',5,6),('quit',43),('thanks',17),('fine',40),('right',31),('amusing',70),
 ('amusing2',74),('correct',67),('path',37),('path2',42),('onepath',38),('what',72),('yours',73),('recognize',35),('truly',59,60),
 ('fair',18,19),('growth',7,8),('holy',10),('society',20,21,22),('value',23),('overcome',69),('shining',27,28),('chance',45),
 ('will',14,15),('passive',2,3),('orthodox',0,1),('never',12,13),('mind',48),('mind2',55),('respond',57)]
os.makedirs(out, exist_ok=True)
hp = butter(2, 60, 'high', fs=R, output='sos')
for name, *n in LINES:
    y = []
    for k, i in enumerate(n):
        s, e = S[i][0] - .05, S[i][1] + .10
        x = a[int(s*R):int(e*R)].copy(); m = int(.02*R); q = int(.09*R)
        x[:m] *= np.linspace(0, 1, m); x[-q:] *= np.cos(np.linspace(0, np.pi/2, q))**2
        if k: y.append(np.zeros(int(min(max(S[i][0] - S[n[k-1]][1] - .15, 0), .30)*R)))
        y.append(x)
    x = sosfilt(hp, np.concatenate(y)); loud = np.abs(x) > .02
    x *= 10**(-15/20) / np.sqrt((x[loud]**2).mean())
    p = np.abs(x).max()
    if p > .95: x = np.tanh(x/p*1.6)/np.tanh(1.6)*.95
    with wave.open(f'{out}/{name}.wav', 'wb') as f:
        f.setnchannels(1); f.setsampwidth(2); f.setframerate(R); f.writeframes((np.clip(x, -1, 1)*32767).astype('<i2').tobytes())
    print('%-10s %.2f s  peak %.2f rms %.1f' % (name, len(x)/R, np.abs(x).max(), 20*np.log10(np.sqrt((x**2).mean()))))
