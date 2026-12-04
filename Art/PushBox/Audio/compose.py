"""Render the original score and interface sounds for PushBox. Requires numpy."""
from pathlib import Path
import wave
import numpy as np

RATE = 32000
BEAT = .75
OUT = Path(__file__).resolve().parent
TAU = 2*np.pi

def time(seconds):
    return np.arange(round(seconds*RATE))/RATE

def hz(note):
    return 440*2**((note-69)/12)

def write(name, samples):
    pcm = np.round(np.clip(samples, -1, 1)*32767).astype('<i2')
    with wave.open(str(OUT/(name+'.wav')), 'wb') as file:
        file.setparams((pcm.shape[1] if pcm.ndim == 2 else 1, 2, RATE, 0, 'NONE', ''))
        file.writeframes(pcm.tobytes())

def bell(note, seconds, decay):
    t=time(seconds)
    phase=TAU*hz(note)*t
    tone=np.sin(phase+.8*np.exp(-7*t)*np.sin(2*phase))+.16*np.sin(phase*3.003)
    return tone*np.minimum(t/.015,1)*np.exp(-t/decay)*np.minimum((seconds-t)/.08,1)

# A sixteen-bar orbit: the second phrase answers the first an octave higher.
bars=[(50,57,61,64),(50,57,61,66),(47,54,57,62),(47,54,57,61),
      (43,50,54,59),(43,50,54,57),(45,52,59,61),(45,52,55,59)]*2
score=np.zeros((round(4*BEAT*len(bars)*RATE),2))
def place(at, signal, pan):
    # Fold releases and stereo echoes across the loop boundary.
    idx=(round(at*RATE)+np.arange(len(signal)))%len(score)
    score[idx]+=signal[:,None]*np.array([np.cos(pan*np.pi/2),np.sin(pan*np.pi/2)])

for i,chord in enumerate(bars):
    at=i*4*BEAT
    for j,n in enumerate(chord):
        t=time(4*BEAT+.65)
        f=hz(n)
        envelope=np.minimum(t/.46,1)*np.clip((t[-1]-t)/.7,0,1)
        pad=.034*envelope*(np.sin(TAU*f*t)+.55*np.sin(TAU*f*1.0018*t)+.13*np.sin(TAU*2*f*t))
        place(at,pad,.18+j*.2)
    for k in (0,2.5):
        place(at+k*BEAT,.095*bell(chord[0]-12,1.45,.52),.5)
    for k,j in enumerate((1,3,2,1) if i%2==0 else (2,1,3,2)):
        if (i+k)%5==0: continue
        onset=at+(k+.5)*BEAT
        melody=.087*bell(chord[j]+12+(12 if i>=8 and k==2 else 0),1.55,.42)
        place(onset,melody,.34 if k%2 else .66)
        place(onset+.375*BEAT,melody*.23,.72 if k%2 else .28)
write('Drift',score)

def sweep(name, lo, hi, duration, harmonics, decay):
    t=time(duration)
    phase=TAU*(lo*t+(hi-lo)*t*t/(2*duration))
    sig=sum(a*np.sin(phase*(i+1)) for i,a in enumerate(harmonics))
    env=np.minimum(t/.014,1)*np.minimum((duration-t)/.05,1)*np.exp(-t/decay)
    write(name,sig*env*.41)

sweep('Thrust',190,49,.35,(.65,.2,.08),.24)
sweep('Roll',116,67,.34,(.56,.34,.09),.41)
sweep('Pivot',320,520,.25,(.54,.19,.11),.22)
sweep('Vault',235,790,.39,(.49,.22,.09),.3)
sweep('Lift',142,421,.89,(.48,.16,.05),.74)
write('Select',bell(81,.14,.032)*.23)
t=time(.98)
reward=np.zeros(len(t))
for n,delay in [(74,0),(81,.13),(85,.27)]:
    offset=round(delay*RATE)
    reward[offset:]+=.24*bell(n,(len(t)-offset)/RATE,.21)
write('Salvage',reward)
