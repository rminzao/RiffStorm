"""RiffStorm original demo. Run in an empty directory with numpy and FFmpeg."""
import numpy as np, json, wave, subprocess, pathlib
rng=np.random.default_rng(413)
sr=44100
bpm=144
beat=60/bpm
B=beat*4
start=2*B
N=round((start+42*B)*sr)
drums,bass,left,right,lead=np.zeros((5,N))
def tsec(d):return np.arange(round(d*sr))/sr
def place(dst,at,x):
    i=round(at*sr)
    if 0<=i<N: dst[i:i+len(x)]+=x[:N-i]
def eq(x,lo,hi,slope=4):
    f=np.fft.rfftfreq(len(x),1/sr)
    return np.fft.irfft(np.fft.rfft(x)/np.sqrt((1+(lo/(f+.1))**slope)*(1+(f/hi)**slope)),n=len(x))
def noise(t,l,h):return eq(rng.standard_normal(len(t)),l,h)
s=np.sin
tau=np.pi*2
t=tsec(.65)
kick=(s(tau*(49*t+2.2*(1-np.exp(-t*53))))*np.exp(-t*12)+.38*noise(t,1200,4300)*np.exp(-t*180))*1.24
snare=.7*s(tau*(182*t+.8*(1-np.exp(-t*75))))*np.exp(-t*20)+1.1*noise(t,940,8900)*np.exp(-t*14)+.38*noise(t,320,5000)*np.exp(-t*8)
hat=noise(t,7400,13800)*np.exp(-t*42)*.42
openhat=noise(t,5600,13700)*np.exp(-t*10)*.34
t=tsec(2.1)
crash=noise(t,4100,14900)*(.54*np.exp(-t*3)+.12*np.exp(-t*1.5))
def string(midi,dur,detune=0,palm=False,solo=False,low=False):
    t=tsec(dur+.03)
    f=440*2**((midi-69+detune)/12)
    phase=tau*f*(t+.00011*(1-np.exp(-t*80)))
    if solo: phase+=.17*s(tau*5*t)*np.minimum(1,t*5)
    y=np.zeros_like(t)
    for h in range(1, min(32,int(10600/f))):
        amp=s(h*2.58)*s(h*1.82)/(h**(1.35 if low else 1.06))
        y+=amp*s(phase*h*(1+.000006*h*h)+rng.uniform(-.12,.12))*np.exp(-t*h*(1.1 if palm else .42))
    y+=noise(t,1700,6100)*.15*np.exp(-t*98)
    return y*np.minimum(t*700,1)*np.minimum(1,np.maximum(0,(dur+.03-t)*35))*np.exp(-t*(10 if palm else .9))
def guitar(at,key,d,muted=False):
    for side,detune in [(left,-.055),(right,.048)]:
        a=at+rng.uniform(0,.008)
        for i,k in enumerate([key,key+7,key+12]):
            place(side,a+.003*i,string(k,d,detune,muted)*[1,.74,.52][i])
for j in range(8):place(drums,beat*j+.01,openhat*(.85 if j%4==0 else .52))
hook=[[64,67,69,71,69,67],[62,66,67,69,67,66],[60,64,67,71,69,67],[62,66,69,74,72,71]]
for bar in range(41):
    at=start+bar*B
    n=bar%4
    end=bar==40
    chorus=12<=bar<20 or 32<=bar<40
    solo=24<=bar<32
    verse=4<=bar<12
    bridge=20<=bar<24
    key=40 if end else ([48,43,50,40] if chorus else [40,50,48,50] if not verse else [40,43,48,47])[n]
    if end or bar%4==0 or (chorus and n==2):place(drums,at,crash)
    for j in ([0] if end else [0,3,4,7] if n%2 else [0,1.5,4,5]):
        place(drums,at+j*beat/2,kick)
    if not end:
        for j in range(8):
            p=at+j*beat/2+rng.uniform(-.003,.003)
            if j in [2,6] or (n==3 and j==7):place(drums,p,snare*.81)
            if n==3 and j==7:place(drums,p+beat/4,snare*.54)
            place(drums,p,(openhat if chorus or j==7 else hat)*(1 if j%2==0 else .68))
    for j in ([0] if end else range(8)):
        place(bass,at+j*beat/2,string(key-12+(7 if j==7 and n%2 else 0),1.85 if end else beat/2-.025,low=True))
    pat=[0] if end else [0,4] if bridge else [0,1,2,3,5,6,7] if verse else [0,3,4,6] if chorus else [0,2,3,4,6]
    for i,j in enumerate(pat):
        a=at+j*beat/2
        d=2.05 if end else ((pat+[8])[i+1]-j)*beat/2-.025
        mute=verse and j not in [0,5]
        guitar(a,key,d,mute)
    if bar<4 or solo or bridge:
        js=[0,2,4,6] if bridge else [0,1,2,3,4,5,6,7] if solo else [0,2,3,4,6,7]
        melody=hook[n]+[64,62]
        if solo and bar>=28:melody=melody[::-1]
        for i,j in enumerate(js):
            a=at+j*beat/2
            d=((js+[8])[i+1]-j)*beat/2-.025
            pitch=melody[i]
            place(lead,a,string(pitch+(12 if solo else 0),d,solo=True))
def amp(x):
    y=np.tanh(eq(x,148,7200)*7)
    return eq(y,105,3800,7)+.23*eq(y,1250,2800)
def delay(x,d):
    i=int(sr*d)
    return np.pad(x[:-i],(i,0))
L,R=amp(left),amp(right)
solo=amp(lead)
g=np.array([L*.39+R*.08+solo*.45+delay(solo,.312)*.13,R*.39+L*.08+solo*.45+delay(solo,.208)*.14])
b=eq(np.tanh(bass*2.6),35,940)*.56
mix=g+b+drums*.84
for x in [mix,g]:
    for i in [0,1]:
        for d,a in [(.028,.09),(.059,.068),(.12,.044),(.181,.026)]:
            x[i]+=delay(x[i],d+i*.008)*a
        x[i,-sr:]*=np.linspace(1,0,sr)
def write(name,x):
    with wave.open(name+'.wav','wb') as w:
        w.setparams((2,2,sr,0,'NONE',''))
        w.writeframes((np.tanh(x.T*1.13)*29200).astype('<i2').tobytes())
    subprocess.run(['ffmpeg','-loglevel','error','-y','-i',name+'.wav',name+'.flac'],check=True)
    pathlib.Path(name+'.wav').unlink()
write('musica',mix)
write('guitarra',g)
from mapas import generate
generate('Asfalto',pathlib.Path.cwd())
pathlib.Path('faixa.json').write_text(json.dumps(dict(titulo='Asfalto',artista='RiffStorm',bpm=bpm,audio='musica.flac')),encoding='utf8')
