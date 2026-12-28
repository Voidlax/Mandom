# the watch being wound, out from under the music: python crown.py episode.wav out.wav
import sys, wave, numpy as np
from scipy.signal import stft, istft
from scipy.ndimage import median_filter
w = wave.open(sys.argv[1]); r = w.getframerate(); assert r == 48000
w.setpos(79 * r)
x = np.frombuffer(w.readframes(4 * r), np.int16).reshape(-1, w.getnchannels()).mean(1) / 32768
f, t, Z = stft(x, r, nperseg=512, noverlap=448); M = np.abs(Z)
H = median_filter(M, (1, 61)); P = median_filter(M, (9, 1))
m = np.clip(P**2 / (P**2 + (1.6 * H)**2 + 1e-12), 0, 1)**1.5
m[f < 350] = 0
y = istft(Z * m, r, nperseg=512, noverlap=448)[1]
y = y[int(.80*r):int(1.52*r)].copy()
y[:240] *= np.linspace(0, 1, 240); y[-4800:] *= np.cos(np.linspace(0, np.pi/2, 4800))**2
y /= np.abs(y).max()
y = np.tanh(y * 6) / np.tanh(6)  # the quiet ones up to the last
y *= 10**(-4/20)
with wave.open(sys.argv[2], 'wb') as o:
    o.setnchannels(1); o.setsampwidth(2); o.setframerate(r); o.writeframes((y*32767).astype('<i2').tobytes())
n = len(y)//18; print(' '.join('%d' % (20*np.log10(np.abs(y[i*n:i*n+n]).max()+1e-9)) for i in range(18)))
