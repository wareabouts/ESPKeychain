"""Parametric first-fit case for the project assembly. Run with /usr/bin/python3 -B case/source/case.py."""
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'case'
sys.path.insert(0,str(ROOT/'design'))
import build as board
from solid import Solid, rect, inspect

# Original assembly datum. Viewed from rear, +X right, +Y down, +Z out of rear.
SIDE=51.0
FRONT, SEAM, BACK = -4.60, 7.20, 14.80
CX,CY = board.W/2,board.H/2
L,T,R,B = CX-SIDE/2,CY-SIDE/2,CX+SIDE/2,CY+SIDE/2
CORNER=3.6
EYE=(-4.35,2.25)
SCREWS=[(-4.35,10.05), (38.35,2.25), (-4.75,42.80), (38.75,42.80)]
PILOT,SHANK,HEAD=1.75,2.5,4.8  # diameters
WINDOW=26.86
PIXEL_X,PIXEL_Y=17.,20.63
PCB_GAP=.28
USB_Y,USB_Z=board.Y+8.9,board.XT+1.60
KEY_Y,KEY_Z=20.,7.2
SLIDE_X,SLIDE_Z=5.9,6.25
DIVIDER_Z, DIVIDER_T=2.35,.64
BUTTON_END=-2.92
SHOULDER=-4.52
ACTION_R=2.60
FLANGE_R=3.8
GUIDE_GAP=.30

def rim(delta):
    return rect(L+delta,T+delta,R-delta,B-delta,CORNER-delta,steps=16)

def shell(front):
    s=Solid()
    if front:
        s.loft(True,FRONT,FRONT+.80,rim(.80),rim(0))
        s.loft(True,FRONT+.80,SEAM-.16,rim(0))
        s.loft(True,SEAM-.16,SEAM,rim(0),rim(.16))
    else:
        s.loft(True,SEAM,SEAM+.16,rim(.16),rim(0))
        s.loft(True,SEAM+.16,BACK-.80,rim(0))
        s.loft(True,BACK-.80,BACK,rim(0),rim(.80))

    # Drop-in PCB well. Extra space beyond the display edge for the pack leads.
    g=PCB_GAP
    s.box(False,-g,-g, -1.20 if front else SEAM-1,34+g,47+g,BACK-1.8)
    s.box(False,-1.40,11.7,1.80,.5,29.6,BACK-1.8)
    pocket_top=SEAM+.10 if front else BACK-2.85
    s.box(False,-2.20,29.0,DIVIDER_Z,36.2,47.28,pocket_top)
    s.box(False,33.8,25.12,DIVIDER_Z,36.2,30.0,pocket_top)
    if front:
        # Seat only the inactive PCB ends. Clear glass, folded flex & header solder.
        for x,y,u,v,z in [(-g,4.20,34+g,42.62,-3.20),(7.46,42.20,26.54,44.32,-3.20),
                          (11.32,-.08,22.68,3.66,-3.32)]:
            s.box(False,x,y,z,u,v,-1.0)
        for x in (2.5,31.5):
            for y in (2.5,44.5):
                s.bore(False,x,y,-1.52,-1.10,1.86)
        # 45-degree flare, then a straight 0.40 mm masking land.
        def aperture(extra):
            a=WINDOW/2+extra
            return rect(PIXEL_X-a, PIXEL_Y-a, PIXEL_X+a, PIXEL_Y+a)
        s.loft(False,FRONT-.10,FRONT+1.0,aperture(1.10),aperture(0))
        s.loft(False,FRONT+1.0,-3.05,aperture(0))
    else:
        # Rear fingers: stops for the PCB and the edges of the removable bridge.
        s.box(True,.40,5.30,.18,3.50,8.90,13.2)
        s.box(True,32.62,.46,.18,33.90,3.80,13.2)
        for x,u in [(-1.90,-.24),(34.24,35.90)]:
            s.box(True,x,30.55,DIVIDER_Z+DIVIDER_T+.16,u,45.82,13.2)
        # Small reaction surfaces on the switch body, clear of both terminal rows.
        for x,u in [(-.13,1.14),(10.66,11.64)]:
            s.box(True,x,.18,4.20,u,2.28,13.2)
        s.box(True,1.44,3.82,4.18,2.62,5.68,13.2)
        s.box(True,1.52,.30,8.20,9.96,2.38,13.2)
        # Button travel load reaches the back shell between the soldered legs.
        s.box(True,4.60,18.62,5.46,7.16,21.08,13.20)
        for y,v in [(14.53,15.78),(24.22,25.42)]:
            s.box(True,1.61,y,5.06,3.83,v,13.2)
        s.box(True,.58,16.26,10.52,4.14,23.74,13.2)
        # Resist insertion force at the opposite XIAO edge. Leave BAT leads beneath.
        s.box(True,10.38,10.02,7.12,board.X-.20,13.90,13.2)
        s.box(True,13.12,18.64,board.XT+.23,15.80,20.08,13.2)
        # IMU end keeper at unused outside edge, away from the header.
        s.box(True,30.24,3.00,board.GT+.22,31.96,4.52,13.2)
        for x,y in board.SERVICE.values():
            s.bore(False,x,y,8.9,BACK+.1,1.46)
            s.bore(False,x,y,BACK-.50,BACK+.10,1.46,2.06)
    # Long overmold tunnel through the entire surplus side strip.
    s.loft(False,34.05,R+1,rect(USB_Y-7.55,USB_Z-3.85,USB_Y+7.55,USB_Z+3.85,.86),axis=0)

    # Cap is laid into the split guide before the cover goes on.
    s.bore(False,KEY_Y,KEY_Z,L-1,SHOULDER+.20,ACTION_R+GUIDE_GAP,axis=0)
    s.bore(False,KEY_Y,KEY_Z,L-.1,L+.60,ACTION_R+GUIDE_GAP+.70,ACTION_R+GUIDE_GAP,axis=0)
    s.bore(False,KEY_Y,KEY_Z,SHOULDER,-1.20,FLANGE_R+GUIDE_GAP,axis=0)
    # The top switch moves laterally 2 mm. Widen the approach for a fingertip.
    def slot(extra):
        return rect(SLIDE_Z-1.40-extra,SLIDE_X-2.82-extra,SLIDE_Z+1.40+extra,SLIDE_X+2.82+extra,.42+extra)
    s.loft(False,T-.20,-.8,slot(1.40),slot(0),axis=1)
    s.loft(False,-.8,.12,slot(0),axis=1)

    # Full-height eye with a lateral exit. A split ring only loops around
    # the front web, whereas a cord can pass straight through both halves.
    x,y=EYE
    s.bore(False,x,y,FRONT-1,BACK+1,2.20,n=64)
    if front:
        s.bore(False,x,y,FRONT-.10,FRONT+.48,2.78,2.20,n=64)
        s.box(False,L-1,y-2.36,.60,x+.06,y+2.36,SEAM+.1)
    else:
        s.bore(False,x,y,BACK-.48,BACK+.10,2.20,2.78,n=64)

    # Counterbored through holes in the back, blind pilots in the front.
    for i,(x,y) in enumerate(SCREWS):
        if front:
            if i in (0,3):
                s.bore(True,x,y,SEAM-.1,SEAM+.64,2.14)
                s.bore(True,x,y,SEAM+.64,SEAM+.90,2.14,1.88)
            s.bore(False,x,y,1.35,SEAM+1.25,PILOT/2,n=32)
            end=SEAM+(.90 if i in (0,3) else 0)
            s.bore(False,x,y,end-.36,end+.10,PILOT/2,PILOT/2+.46,n=32)
        else:
            if i in (0,3): s.bore(False,x,y,SEAM-.10,SEAM+1.14,2.40)
            s.bore(False,x,y,SEAM-.50,BACK+.50,SHANK/2)
            s.bore(False,x,y,BACK-2.00,BACK+.50,HEAD/2)
            s.bore(False,x,y,BACK-.30,BACK+.10,HEAD/2,HEAD/2+.40)
            # Two short bridge steps support the first circular perimeter
            # above the counterbore when the exterior is on the bed.
            h=SHANK/2
            s.box(False,x-h,y-HEAD/2,BACK-2.18,x+h,y+HEAD/2,BACK-1.99)
            s.box(False,x-h,y-h,BACK-2.36,x+h,y+h,BACK-2.10)
    return s

def cap():
    s=Solid()
    for a,b,r,t in [(L-1.15,L-.75,ACTION_R-.40,ACTION_R),(L-.75,SHOULDER,ACTION_R,ACTION_R),
                    (SHOULDER,BUTTON_END-.20,FLANGE_R,FLANGE_R),
                    (BUTTON_END-.20,BUTTON_END,FLANGE_R,FLANGE_R-.20)]:
        s.bore(True,KEY_Y,KEY_Z,a,b,r,t,axis=0)
    return s

def bridge():
    s=Solid()
    # Print smooth pack side down, with four feet projecting from the
    # underside. Feet bear on unused PCB areas if the bridge deflects.
    z=DIVIDER_Z
    s.box(True,-1.92,25.40,z,35.92,46.94,z+DIVIDER_T,.65)
    s.box(False,-2.30,24.90,2.0,1.18,29.36,3.60)
    for x in [1.30,29.50]:
        for y in [30.40,40.68]:
            s.box(True,x,y,.16,x+3.2,y+3.0,z+.16,.45)
    return s

def models():
    parts={}
    for name,obj in [('Front',shell(True)),('Back',shell(False)),('Button',cap()),('Divider',bridge())]:
        parts[name]=obj.mesh()
        inspect(name,parts[name])
    return parts

def assembly(parts):
    original=board.groups.copy()
    try:
        for label in list(board.groups):
            if label.startswith('05 '): del board.groups[label]
        for name,tris in parts.items():
            board.part('Case / '+name,{'Front':-.65,'Back':3.1,'Button':1.58,'Divider':.63}[name])
            color={'Front':'235165','Back':'203f52','Button':'fa8a2e','Divider':'abd3c6'}[name]
            for a,b,c in tris: board.tri(a,b,c,color)
        return board.make_glb()
    finally:
        board.groups.clear()
        board.groups.update(original)

if __name__=='__main__':
    parts=models()
    (OUT/'Assembly.glb').write_bytes(assembly(parts))
    from printing import export
    from preview import render
    from preview_sheet import make_pdf
    export(parts,OUT/'print')
    render(OUT/'Assembly.glb',OUT/'Preview.html')
    (OUT/'Fit-sheet.pdf').write_bytes(make_pdf())
