"""Offline Chinese arcade voice bank. Uses only installed Windows voices."""
from pathlib import Path
import json
import os
from subprocess import run
from fractions import Fraction
import wave
import numpy as np
from scipy import signal

ROOT = Path(__file__).resolve().parents[1]
TMP = ROOT / 'build' / 'cast-voice'
OUT = ROOT / 'res' / 'audio'
RATE = 22050
TMP.mkdir(parents=True, exist_ok=True)

# A single WinRT process renders the complete offline set, selecting the voice
# explicitly by language and display name. No machine registration is needed.
RENDER = r"""
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$api = [Windows.Media.SpeechSynthesis.SpeechSynthesizer,Windows.Media.SpeechSynthesis,ContentType=WindowsRuntime]
$streamType = [Windows.Media.SpeechSynthesis.SpeechSynthesisStream,Windows.Media.SpeechSynthesis,ContentType=WindowsRuntime]
$method = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Length -eq 1 -and
    $_.GetGenericArguments().Length -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'
} | Select-Object -First 1
$await = $method.MakeGenericMethod($streamType)
$engine = New-Object -TypeName Windows.Media.SpeechSynthesis.SpeechSynthesizer
$jobs = Get-Content -LiteralPath (Join-Path $env:IMPACT_VOICE_DIR 'jobs.json') -Encoding UTF8 -Raw | ConvertFrom-Json
foreach ($job in $jobs) {
    $v = $api::AllVoices | Where-Object { $_.Language -eq 'zh-CN' -and $_.DisplayName -like ('*'+$job.voice+'*') } | Select-Object -First 1
    if ($null -eq $v) { throw "Missing offline zh-CN voice: $($job.voice)" }
    $engine.Voice = $v
    $engine.Options.AudioPitch = [double]$job.pitch
    $engine.Options.SpeakingRate = [double]$job.speed
    $engine.Options.AppendedSilence = 1
    $engine.Options.PunctuationSilence = 1
    if ($job.line.StartsWith('<')) {
        $xml = '<speak version="1.0" xmlns="http://www.w3.org/2001/10/synthesis" xml:lang="zh-CN">'+$job.line+'</speak>'
        $op = $engine.SynthesizeSsmlToStreamAsync($xml)
    } else {
        $op = $engine.SynthesizeTextToStreamAsync([string]$job.line)
    }
    $stream = $await.Invoke($null,@($op)).GetAwaiter().GetResult()
    $inputStream = [System.IO.WindowsRuntimeStreamExtensions]::AsStreamForRead($stream)
    $file = [System.IO.File]::Create((Join-Path $env:IMPACT_VOICE_DIR ($job.stem+'.wav')))
    try { $inputStream.CopyTo($file) } finally {
        $file.Dispose()
        $inputStream.Dispose()
        $stream.Dispose()
    }
}
$engine.Dispose()
"""

def render(jobs):
    rows = [dict(stem=k, voice=v, speed=r, pitch=p, line=t) for k,(v,r,p,t) in jobs.items()]
    (TMP/'jobs.json').write_text(json.dumps(rows,ensure_ascii=False),encoding='utf-8')
    run(['powershell.exe','-NoProfile','-NonInteractive','-Command',RENDER],
        env=dict(os.environ,IMPACT_VOICE_DIR=str(TMP)),check=True)

def count(ms):
    return round(ms*.001*RATE)

def read(path):
    with wave.open(str(path),'rb') as f:
        assert f.getnchannels()==1 and f.getsampwidth()==2
        rate=f.getframerate()
        x=np.frombuffer(f.readframes(f.getnframes()),'<i2').astype(np.float64)/32768
    if rate!=RATE:
        ratio=Fraction(RATE,rate)
        x=signal.resample_poly(x,ratio.numerator,ratio.denominator)
    return x

def write(path,x):
    with wave.open(str(path),'wb') as f:
        f.setparams((1,2,RATE,len(x),'NONE',''))
        f.writeframes(np.rint(np.clip(x,-.999,.999)*32767).astype('<i2').tobytes())

def trim(x):
    loud=np.flatnonzero(abs(x)>abs(x).max()*.012)
    return x[max(0,loud[0]-count(20)):loud[-1]+count(30)]

# The style and attack live in the pitches and dynamics. The stock voices
# are fully local. Only the five calls that ship are resynthesized here.
LINES={
    'rei':('Huihui',1.31,1.15,'<prosody pitch="-2st">全部</prosody><break time="50ms"/><prosody pitch="+3st">归零！</prosody>'),
    'ryo':('Kangkang',1.20,1.24,'<prosody pitch="-3st">一拳</prosody><break time="65ms"/><prosody pitch="+3st">破晓！</prosody>'),
    'saku':('Kangkang',1.23,1.30,'起风了！'),
    'shion':('Yaoyao',1.10,.91,'收刀。'),
    'hina':('Yaoyao',1.32,1.28,'星雨降临！'),
}

# Relative position, playback step, emphasis in dB. Use one continuous
# source clock through each syllable group to retain consonant joins.
SHAPES={
    'rei':[(0,1,-1),(.18,.97,0),(.39,1.05,-1),(.49,.90,-3),(.56,1.00,1),
           (.70,1.04,2),(.79,1.24,4.5),(.90,1.14,5.5),(1,1.02,-3)],
    'ryo':[(0,.94,-1),(.13,.84,0),(.31,.93,3),(.41,.92,3),(.47,.94,-2),
           (.58,.86,.5),(.67,.95,2),(.77,1.04,2.8),(.87,1.02,5),(.98,.87,3),(1,.86,0)],
    'saku':[(0,1.03,-2),(.25,1.01,0),(.43,1.15,3),(.59,1.16,4),(.72,1.08,3),(.83,1.20,4),(1,1.24,0)],
    'shion':[(0,1,-1),(.2,.97,-1),(.40,.90,-2),(.52,.94,0),(.72,.91,1.5),(.93,.81,-1),(1,.84,-6)],
    'hina':[(0,1.02,0),(.22,.99,-2),(.45,1.08,1),(.59,1.06,3),(.66,.97,2),(.81,1.11,1),(.93,1.27,0),(1,1.16,-2)],
}

def contour(x,points):
    time,step,db=np.array(points).T
    phase=np.linspace(0,1,len(x))
    y=np.arange(len(x))
    t=np.cumsum(1/np.interp(phase,time,step))
    return np.interp(np.arange(t[-1]),t,x*10**(np.interp(phase,time,db)/20))

def filt(x,cut,kind='low'):
    return signal.sosfilt(signal.butter(2,cut,kind,fs=RATE,output='sos'),x)

def shape(x,level=1.25):
    # Medium-time automatic leveling, without raising the tails or room noise.
    a=filt(x*x,18).clip(0)
    g=(a+.002)**(-.29)
    y=x*g
    return np.tanh(y*level)

def shifted(x,dt,step,n):
    src=(np.arange(n)-count(dt))*step
    return np.interp(src,np.arange(len(x)),x,left=0,right=0)

def room(x,ms,gain,seed):
    # Band-limited early reflections followed by a dark, exponentially
    # decaying diffusion field. The direct voice always leads.
    rng=np.random.default_rng(seed)
    time=np.arange(count(ms))/RATE
    ir=filt(rng.standard_normal(len(time)),3600)
    ir*=np.exp(-5*time/time[-1])
    ir[:count(12)]=0
    ir*=gain/np.linalg.norm(ir)
    ir[0]=1
    return signal.fftconvolve(x,ir)

def process(hero,x):
    speed={'rei':1.45,'ryo':1.27,'saku':1.55,'shion':1.32,'hina':1.32}[hero]
    x=filt(x,85 if hero=='ryo' else 130,'high')
    x=contour(x,SHAPES[hero])
    x/=abs(x).max()
    presence=filt(x,[1400,4100],'band')
    warmth=filt(x,[160,620],'band')
    x=shape(.75*x+.23*presence+(.44 if hero=='ryo' else .13)*warmth,speed)
    x/=abs(x).max()
    # Each actor has a recognisable acoustic signature. These are
    # deliberately short to survive the four effect handles on hardware.
    delay,tail,blend,detune,room_mix={
        'rei':(18,165,.145,.985,.18),
        'ryo':(14,145,.22,.973,.15),
        'saku':(47,245,.21,1.018,.21),
        'shion':(58,260,.23,.998,.18),
        'hina':(30,199,.16,1.026,.15),
    }[hero]
    n=len(x)+count(delay+33)
    src=x
    x=np.pad(src,(0,n-len(src)))
    x+=blend*shifted(src,delay,detune,n)
    if hero=='ryo':
        # A clipped parallel low-mid band brings out the growl on a tiny
        # speaker. Keep fundamentals in the main signal.
        x+=.20*np.tanh(filt(x,[120,740],'band')*2.3)
    if hero=='shion':
        x+=.11*shifted(src,85,.967,n)
    if hero=='saku':
        x+=.10*shifted(src,101,1.01,n)
    if hero=='hina':
        x+=.12*filt(shifted(src,21,1.22,n),2900,'high')
    x=room(x,tail,room_mix,91+list(LINES).index(hero))
    x=filt(filt(x,105,'high'),7950)
    x=np.tanh(x*(.91 if hero=='ryo' else 1.19))
    x=x[:count(1200)]
    x[:count(7)]*=np.linspace(0,1,count(7))
    x[-count(39):]*=np.linspace(1,0,count(39))
    return x*(10**(-2.6/20)/abs(x).max())

def db(v):
    return 20*np.log10(max(v,1e-10))

def verify(hero,x):
    dur=len(x)/RATE
    loud=np.flatnonzero(abs(x)>.12)
    print(f'{hero:<6} {dur:.3f}s  central {loud[0]*1000/RATE:.0f}..{loud[-1]*1000/RATE:.0f} ms'
          f'  peak {db(abs(x).max()):.1f}  rms {db(np.sqrt(np.mean(x*x))):.1f} dBFS')
    assert .65<=dur<=1.22 and .5<abs(x).max()<.9
    assert np.sqrt(np.mean(x*x))>.082

def main():
    import argparse
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--check',action='store_true')
    p.add_argument('--reuse',action='store_true')
    opt=p.parse_args()
    if not opt.reuse and not opt.check:
        render(LINES)
    tape=[]
    for hero in LINES:
        dest=OUT/('voice_'+hero+'.wav')
        if not opt.check:
            x=process(hero,trim(read(TMP/(hero+'.wav'))))
            write(dest,x)
        x=read(dest)
        with wave.open(str(dest),'rb') as f:
            assert f.getparams()[:3]==(1,2,RATE)
            assert dest.stat().st_size<=61440
        verify(hero,x)
        tape.extend([x,np.zeros(count(164))])
    if not opt.check:
        write(TMP/'cast.wav',np.concatenate(tape))

if __name__=='__main__':
    main()
