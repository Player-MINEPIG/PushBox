"""Render the bilingual milestone trailer. Run with Python, Pillow and FFmpeg on Windows."""
from pathlib import Path
from functools import lru_cache
import subprocess as sp
import math, sys
from PIL import Image, ImageDraw, ImageFont, ImageOps, ImageEnhance

HERE = Path(__file__).resolve().parent
ART = HERE.parent / 'PushBox'
OUT = HERE / 'SixFaces.mp4'
TMP = HERE.parents[1] / '.local/trailer'
TMP.mkdir(parents=True, exist_ok=True)
FPS = 30
white, mint, gold, muted = '#f7faff','#66f3df','#ffda66','#c6d9ef'
bg = ImageEnhance.Brightness(ImageOps.fit(Image.open(ART/'Starfield.png').convert('RGB'),(2040,1080))).enhance(.51)
@lru_cache(None)
def asset(name):
    return Image.open((ART if name in ('Gyro','Vault','Magnet') else HERE/'stills')/(name+'.png')).convert('RGBA')
@lru_cache(None)
def font(size,bold):
    return ImageFont.truetype('C:/Windows/Fonts/msyh'+('bd' if bold else '')+'.ttc',size)
def label(x,y,s,size,color=white,b=True,anchor='lm'):
    d.text((x,y),s,font=font(size,b),fill=color,anchor=anchor)
def put(name,x,y,w):
    a=asset(name)
    a=a.resize((int(w),round(w*a.height/a.width)),Image.Resampling.LANCZOS)
    frame.paste(a,(round(x-a.width/2),round(y-a.height/2)),a)
def ease(t):
    t=max(0,min(1,t))
    return t*t*(3-2*t)
def caption(c,e):
    d.rectangle((0,821,1920,1080),'#071329')
    d.rectangle((885,821,1035,826),mint)
    label(960,911,c,62,anchor='mm')
    label(960,1001,e,41,muted,False,'mm')
def stat(n,c,e,t,color):
    label(122,157,'六面机巧    /    PUSHBOX',32,muted)
    label(108,403+round(45*(1-ease(t/.34))),n,294,color)
    label(128,635,c,84)
    label(132,747,e,47,muted,False)
    d.rectangle((132,842,132+int(480*min(t/4.5,1)),847),color)
def route(t):
    label(120,88,'六面机巧    /    PUSHBOX',32,muted)
    label(1790,88,'玩法示意   /   HOW TO PLAY',28,muted,False,'rm')
    lit=t>=1.35
    for i in range(4):
        x,y=573+258*i,637-78*i
        col=[mint,mint if lit else '#d1d9e9','#aac0d9',gold if lit else '#8894a9'][i]
        for dy,r,fill in [(26,1,'#254568'),(0,1,col),(0,.88,'#16324a'),(0,.85,col)]:
            d.polygon([(x+int(a*r),y+dy+int(b*r)) for a,b in [(0,-74),(244,0),(0,74),(-244,0)]],fill)
        if i==1:
            d.polygon([(x,y-32),(51+x,y),(x,y+32),(x-51,y)],'#ffffff' if lit else '#496389')
            if lit and t<2.1:
                r=int(80+150*(t-1.35))
                d.ellipse((x-r,y-r//2,x+r,y+r//2),outline=mint,width=4)
        if i==3:
            d.ellipse((x-60,y-25,x+60,y+25),outline='#67552b',width=7)
            d.ellipse((x-12,y-7,x+12,y+7),fill='#67552b')
    u=ease((t-.48)/.71)+ease((t-2.14)/.6)+ease((t-2.97)/.62)
    put('cube',573+258*u,637-78*u-138-86*ease((t-3.75)/.65),313)
    caption('在信标上停稳，全部点亮后抵达终点','Stop on each beacon to light it, then reach the exit.')
def render(k):
    global frame,d
    t=k/FPS
    x=int(t*3)
    frame=bg.crop((x,0,x+1920,1080))
    d=ImageDraw.Draw(frame)
    if t<7.5:
        shot=Image.open(TMP/f'{k:04}.jpg')
        frame.paste(shot,(0,0))
        d.rectangle((64,45,426,117),'#071329')
        label(89,80,'六面机巧   /   PUSHBOX',29,mint)
        if t<4.5:
            caption('给方块的六个面装上组件','Fit modules to the six faces of your cube.')
        else:
            caption('用推进器移动，翻滚方块改变组件朝向','Thrust to move. Roll to change which way your modules face.')
    elif t<12:
        route(t-7.5)
    elif t<16.5:
        u=t-12
        stat('5','种组件','Module types',u,mint)
        for j,(name,c,e) in enumerate([('T_Thruster','推进器','Thruster'),('T_Roller','翻滚器','Roller'),('Gyro','回转盘','Turntable'),('Vault','跨隙足','Gap jumper'),('Magnet','磁引器','Magnet')]):
            x,y=[(930,315),(1290,315),(1650,315),(1110,706),(1470,706)][j]
            v=ease((u-j*.21)/.37)
            if v<.02: continue
            put(name,x,y+int(45*(1-v)),180+8*math.sin(u*3-j))
            label(x,y+138,c,42,anchor='mm')
            label(x,y+196,e,31,muted,False,'mm')
    elif t<21:
        u=t-16.5
        stat('18','种地块','Tile types',u,'#bba6ff')
        put('ice',1300,490,1040+30*u)
        label(1300,872,'滑过冰面，跨过断口',44,anchor='mm')
        label(1300,942,'Glide across ice. Jump the gap.',33,muted,False,'mm')
    elif t<25.5:
        u=t-21
        stat('60','个关卡布局','Level layouts',u,gold)
        put('height',1340,449,486+13*u)
        label(1340,877,'普通 30 关   /   困难 30 关',44,anchor='mm')
        label(1340,944,'30 Normal levels   /   30 Hard levels',33,muted,False,'mm')
    else:
        u=t-25.5
        label(132,171,'六面机巧',116)
        label(140,294,'P U S H B O X',39,mint)
        put('hero',1415,283+10*math.sin(u*1.7),444)
        for j,(c,e) in enumerate([('GitHub 公开源码，供非商用学习','Source on GitHub for non-commercial study.'),('Windows 试玩版开放下载','Download the Windows demo now.'),('Steam 上线筹备中','A Steam release is in the works.')]):
            y=466+172*j
            label(142,y,c,51,[white,mint,gold][j])
            label(144,y+72,e,34,muted,False)
        put('qr',1415,717,328)
        label(1415,934,'扫码下载   /   DOWNLOAD',30,mint,True,'mm')
        label(142,1000,'github.com/Player-MINEPIG/PushBox',32,white,False)
    if k>=975: frame=ImageEnhance.Brightness(frame).enhance((989-k)/15)
    return frame

def ff(*args):
    return ['ffmpeg','-loglevel','error','-y',*map(str,args)]
def main():
    for name,start,count,vf in [('Refit',0,135,'crop=1280:616:0:49,scale=1708:822,pad=1920:822:106:0:0x050b21'),('JellyStop',135,90,'scale=1580:885,pad=1920:886:170:0:0x050b21')]:
        sp.run(ff('-i',ART/(name+'.mp4'),'-vf','fps=30,'+vf,'-frames:v',count,'-q:v',2,'-start_number',start,TMP/'%04d.jpg'),check=True)
    if '--preview' in sys.argv:
        sheet=Image.new('RGB',(960,1080))
        for i,k in enumerate([32,163,272,429,559,690,820,951]):
            sheet.paste(render(k).resize((480,270)),(i%2*480,i//2*270))
        sheet.save(TMP/'preview.jpg',quality=94)
        return
    sounds=[('Select',1.8),('Thrust',4.85),('Thrust',8),('Pivot',8.85),('Thrust',9.65),('Thrust',10.48),('Lift',11.2),('Roll',12),('Pivot',16.5),('Vault',21),('Salvage',25.5)]
    inputs=['-i',ART/'Audio/Drift.wav']
    filters=['[1:a]volume=0.87[m]']
    mix='[m]'
    for i,(name,at) in enumerate(sounds,2):
        inputs+=['-i',ART/'Audio'/(name+'.wav')]
        filters.append(f'[{i}:a]adelay={round(at*1000)}:all=1,volume=0.48[s{i}]')
        mix+=f'[s{i}]'
    filters.append(mix+f'amix=inputs={len(sounds)+1}:normalize=0,volume=9dB,alimiter=limit=0.94,afade=t=out:st=30:d=3[a]')
    with sp.Popen(ff('-f','rawvideo','-pix_fmt','rgb24','-s','1920x1080','-r',FPS,'-i','pipe:0',*inputs,'-filter_complex',';'.join(filters),'-map','0:v','-map','[a]','-t',33,'-c:v','libx264','-preset','fast','-crf',18,'-pix_fmt','yuv420p','-c:a','aac','-ar',48000,'-b:a','192k','-movflags','+faststart',OUT),stdin=sp.PIPE) as proc:
        for k in range(990):
            proc.stdin.write(render(k).tobytes())
    if proc.returncode: raise SystemExit(proc.returncode)
if __name__=='__main__':
    main()
