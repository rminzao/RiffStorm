"""Recria os cinco mapas das gravações desta edição. Uso: python mapas.py Asfalto|Pitty PASTA"""
import json
from collections import Counter
from pathlib import Path

FILES = ("facil", "medio", "dificil", "especialista", "insano")
LANES = (3, 4, 5, 5, 5)
# Shapes with two left hand buttons and one right or vice versa.
DOUBLE = ((0, 2), (1, 3), (2, 4), (1, 3), (1, 4))
TRIPLE = ((0, 2, 4), (1, 3, 4), (0, 1, 2), (0, 2, 3), (1, 2, 4))


def build(events, level):
    chart = []
    previous = None
    for k, (t, base, size, length) in enumerate(events):
        gap = events[k+1][0]-t if k+1 < len(events) else 3500
        assert gap >= 100, (t, gap)
        lane = round(base*(LANES[level]-1)/4)
        # Alternate fingers on fast repeated attacks, preserving sustained phrases.
        if previous and gap < 310 and previous == (lane,) and size == 1:
            lane = lane+1 if lane < LANES[level]-1 else lane-1
        shape = (lane,) if size == 1 else DOUBLE[lane] if size == 2 else TRIPLE[lane]
        duration = max(0, min(length, gap-105))
        if duration < 190:
            duration = 0
        chart.extend([t, l, duration] for l in sorted(shape))
        previous = shape
    return chart


def asfalto(level):
    # Match the 144 BPM composition, including its eight-beat count-in.
    events = []
    hook = [[64,67,69,71,69,67],[62,66,67,69,67,66],[60,64,67,71,69,67],[62,66,69,74,72,71]]
    for bar in range(41):
        n = bar % 4
        t0 = 8 + bar*4
        end = bar == 40
        verse = 4 <= bar < 12
        chorus = 12 <= bar < 20 or 32 <= bar < 40
        bridge = 20 <= bar < 24
        solo = 24 <= bar < 32
        rhythm = ([0] if end else [0,4] if bridge else [0,1,2,3,5,6,7] if verse
                  else [0,3,4,6] if chorus else [0,2,3,4,6])
        lead = ([0,2,3,4,6,7] if bar < 4 else [0,2,4,6] if bridge else list(range(8)) if solo else [])
        melody = hook[n]+[64,62]
        if solo and bar >= 28:
            melody.reverse()
        active = lead or rhythm
        if level == 0:
            slots = active[:1] + [j for j in active if j in (4,5)][:1]
            if chorus and n == 3:
                slots.append(6)
        elif level == 1:
            slots = [j for j in active if j in (0,2,4,5,6) and not (j==5 and 4 in active)]
            if chorus and n in (0,2):
                slots.append(3)
        elif level == 2:
            slots = [j for j in active if not ((solo and j in (1,5)) or (verse and j in (1,7)))]
        else:
            slots = active.copy()
        if level == 4 and not end:
            # Answer the lead with the eighth-note bass line, and follow the snare fills.
            if chorus or verse or bar < 4:
                slots = list(range(8))
            if n == 3 and not bridge:
                slots.append(7.5)
            if n % 2 == 0 and (solo or verse):
                slots.append(1.5)
        for j in sorted(set(slots)):
            t = round((t0+j/2)*60000/144)
            if j in lead:
                lane = round((melody[lead.index(j)]-60)*4/14)
            elif j in rhythm:
                lane = ([0,2,3,1][n] + int(j in (3,6))) % 5
            else:
                lane = (n+int(2*j)+1)%5
            size = 1
            if level >= 2 and j == 0 and (chorus or end or (verse and n==0)):
                size = 2
            if level >= 3 and j in rhythm and (j == 0 or (chorus and j==4)):
                size = 2
            if level >= 3 and (end or (chorus and j==0 and (n==0 or level==4))):
                size = 3
            if level == 4 and j in rhythm and j in (3,6) and not solo:
                size = 2
            if level == 4 and j == 0 and (bridge or (verse and n==0)):
                size = 3
            following = next((s for s in active if s>j),8)
            length = round((following-j)*60000/288)-100 if j in active else 0
            if verse and j not in (0,5):
                length = 0
            events.append((t, lane, size, 1975 if end else length))
    return build(events,level)


def attacks(folder):
    import numpy as np
    import subprocess
    raw = subprocess.check_output(["ffmpeg","-loglevel","error","-i",str(folder/"musica.flac"),
                                   "-ar","44100","-ac","2","-f","f32le","-"])
    x = np.frombuffer(raw,"<f4").reshape(-1,2)
    if abs(len(x)/44100-222.099)>.05:
        raise ValueError("A duração não confere com a gravação mapeada.")
    x = x[:len(x)//2*2].reshape(-1,2,2).mean(1)
    def flux(z):
        frames = np.lib.stride_tricks.sliding_window_view(np.pad(z,(512,512)),1024)[::110]
        spec = np.concatenate([abs(np.fft.rfft(frames[i:i+1024]*np.hanning(1024)))[:,:400].astype('f')
                               for i in range(0,len(frames),1024)])
        u = np.log1p(spec*2)
        delta = np.pad(np.maximum(0,u[2:]-u[:-2]),((1,1),(0,0)))
        env = np.array([delta[:,i:j].mean(1) for i,j in [(1,7),(7,30),(30,110),(110,400)]])
        return env/np.maximum(.0001,np.percentile(env,90,axis=1)[:,None])
    mid = flux(x.mean(1))
    side = flux((x[:,0]-x[:,1])*.5)
    energy = .62*(side.T@[.12,.38,.35,.15])+.38*(mid.T@[.2,.34,.31,.15])
    frames = np.arange(len(energy))*110/22050
    def peak(t, window):
        idx = np.arange(*np.searchsorted(frames,[t-window,t+window]))
        k = idx[np.argmax(energy[idx]*np.exp(-.26*((frames[idx]-t)/window)**2))]
        return round(float(frames[k])*1000),float(energy[k])
    return [peak(1.67+i*60/212,.074) for i in range(768)],peak


def pitty(level, grid, peak):
    # Follow the repeating 3+3+2 guitar accents, the sustained break and final chord.
    D,B,G,A,Bb,E = 4,2,0,1,3,3
    verse = [D,D,B,B]
    chorus = [G,A,D,B,G,A,B,B]
    roots = verse*6+[A]*4+chorus*2+[G,A,Bb,A,A]+verse*3+[A]*4+chorus*2+[G,A,B,B]*2+[G,A,B,D,G,A,B]
    figures = [[0,1,2,2,1,2,3,2],[1,2,3,3,2,3,4,2],[2,3,4,1,2,1,0,1],[3,2,1,3,2,1,2,3],[4,3,2,2,3,2,1,3]]
    events=[]
    for bar, root in enumerate(roots):
        refrain = 28<=bar<47 or 65<=bar<=94
        if bar==48:
            continue
        pattern = figures[root].copy()
        if bar in (30,38,67,75,92):
            pattern[6]=E
        if bar and roots[bar-1]==root and root in (D,B):
            pattern[3],pattern[6]=pattern[6],pattern[3]
        if level==0:
            slots=[0,3,6] if refrain and bar%2==0 else [0,3]
        elif level==1:
            slots=[0,3,6]+([5] if refrain and bar%2==0 else [])
        elif level==2:
            slots=[0,3,6]+[j for j in (2,5,7) if grid[bar*8+j][1]>.99 or (refrain and j in (2,5))]
        elif level==3:
            slots=[j for j in range(8) if j in (0,3,6) or grid[bar*8+j][1]>.88 or (refrain and j in (2,5,7))]
        else:
            slots=list(range(8))
        if bar in (47,95):
            slots=[0]
        if bar==46 and level in (1,2):
            slots=[0,3,4,5,6] if level==2 else [0,3,5]
        for j in sorted(slots):
            i=bar*8+j
            t,strength=grid[i]
            lane=pattern[j]
            size=1
            if level>=2 and j==0 and (bar%4==0 or refrain or bar==95):
                size=2
            if level>=3 and (j==0 or (j==6 and refrain)):
                size=2
            if level>=3 and j==0 and (bar in (28,36,46,65,73,81,89,95) or (level==4 and refrain and bar%2==1)):
                size=3
            if level==4 and (j==3 or (j==6 and strength>1.5)):
                size=2
            length=0
            if (j==0 and bar%4==0) or (j==3 and bar%4==1) or (j==6 and bar%3==2):
                length=680
            if bar==47:
                length=1940
            if bar==95:
                length=2670
            events.append((t,lane,size,length))
            if level==4 and bar not in (47,95) and j not in (0,3,6):
                # Extra strokes are measured transients between the grid anchors.
                middle,attack=peak((t+grid[i+1][0])/2000,.035)
                if attack>.83 and min(middle-t,grid[i+1][0]-middle)>=112:
                    events.append((middle,(lane+2)%5,1,0))
    return build(events,level)


def generate(track,folder):
    inputs=attacks(folder) if track=='Pitty' else None
    count=0
    for level,name in enumerate(FILES):
        chart=pitty(level,*inputs) if inputs else asfalto(level)
        last=[-1000]*5
        for t,l,d in chart:
            assert t-last[l]>=90 and l<LANES[level] and d>=0
            last[l]=t+d
        groups=Counter(Counter(t for t,_,_ in chart).values())
        assert len(chart)>count and max(groups)==[1,1,2,3,3][level]
        assert len(set(l for _,l,_ in chart))==LANES[level]
        count=len(chart)
        print(track,name,count,dict(groups),sum(1 for t,l,d in chart if d))
        (folder/(name+'.json')).write_text(json.dumps(chart,separators=(',',':')),encoding='utf8')


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument("track",choices=["Asfalto","Pitty"])
    parser.add_argument("folder",type=Path)
    args=parser.parse_args()
    generate(args.track,args.folder)
