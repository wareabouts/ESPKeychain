"""Rebuild the Blender-compatible assembly, offline viewer and print template.
Standard library only. All measurements in mm. Rear view, X right, Y down,
Z out of the back, zero at the rear surface of the OLED PCB.
"""
from pathlib import Path
from math import sin, cos, pi, dist, sqrt, atan2, ceil
from collections import defaultdict
import struct, json, base64, zipfile

OUT = Path(__file__).resolve().parents[1]
HERE = Path(__file__).resolve().parent
W, H, PITCH = 34., 47., 2.54
# XIAO placement derives from the desired clock and data columns.
pinx = [round(W/2+(n-1.5)*PITCH, 3) for n in range(8)]
X = pinx[2] - PITCH - (21-6*PITCH)/2
Y = 5.
GY = (pinx[0]-1.27, 1.5-1.27, 20.32, 15.6)
CELL = (1.35, 26., 32.3, 20.5)
BTN = (0.4,16,4.,8.)
SW = (1.35,.1,9.1,3.5)
# Rear view with USB to the right. Approximate centres only.
SERVICE = {'RESET':(X+20.02,Y+1.8),'BOOT':(X+20.02,Y+16)}
# Measured values on the bench should replace these assumptions.
IMU_Z = 4.2
IMU_T = 1.2
XIAO_Z = IMU_Z + IMU_T + 1.85
XIAO_T = 1.2
XT = XIAO_Z + XIAO_T
GT = IMU_Z + IMU_T
TOP = round(Y + (17.8-6*PITCH)/2, 3)
BOT = round(TOP + 6*PITCH, 3)
XTAGS = ['D6','D5','D4','D3','D2','D1','D0']
BTAGS = ['D7','D8','D9','D10','3V3','GND','VBUS']
ITAGS = ['VCC','GND','SCL','SDA','XDA','XCL','AD0','INT']
Xpads = {s:(x,y) for row,y in [(XTAGS,TOP),(BTAGS,BOT)] for s,x in zip(row,pinx[1:])}
Ipads = {s:(x,1.5) for s,x in zip(ITAGS,pinx)}
colors = dict(VCC='ef6753',GND='424b62',SCL='f7b31c',SDA='08bfb5',KEY='9766e6',
              POS='d83042',NEG='292737',WAKE='288ad0',SENSE='00786b',TAP='c35329',BLEED='5966bc',
              SOUND='cf457a')
pcb='1663a1'; imu='244f9c'; black='222d37'; chip='232933'; steel='b3bfca'
silk='f7f6ea'; brass='e6bc6a'; dark='111824'; plastic='38424c'
groups = {}
bounds=[]
def part(name,layer,net=None):
    global group
    group = groups[name] = dict(name=name,layer=layer,net=net,mesh=defaultdict(list))
def tri(a,b,c,col):
    # Mirroring Y when converting to glTF requires reversing the winding.
    group['mesh'][col].extend([a,c,b])
def quad(a,b,c,d,col):
    tri(a,b,c,col);tri(a,c,d,col)
def vadd(a,b):return tuple(u+v for u,v in zip(a,b))
def mul(a,s):return tuple(u*s for u in a)
def sub(a,b):return vadd(a,mul(b,-1))
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def unit(a):return mul(a,1/sqrt(sum(u*u for u in a)))
def rod(a,b,r,col,n=12):
    d=unit(sub(b,a))
    u=unit(cross(d,(0,0,1) if abs(d[2])<.99 else (0,1,0)))
    v=cross(d,u)
    vec=[vadd(mul(u,r*cos(2*pi*i/n)),mul(v,r*sin(2*pi*i/n))) for i in range(n)]
    for i,t in enumerate(vec):
        p=vec[i-1]
        aa,ab,ba,bb=[vadd(x,y) for x in (a,b) for y in (p,t)]
        quad(aa,ab,bb,ba,col);tri(a,ab,aa,col);tri(b,ba,bb,col)
def disk(x,y,z,r,h,col,n=24):rod((x,y,z),(x,y,z+h),r,col,n)

def bend_path(pts,radius=1.8):
    """Trim each corner to a tangent circular arc. Keep both terminal positions."""
    path=[pts[0]]
    for i,(a,b,c) in enumerate(zip(pts,pts[1:],pts[2:])):
        left,right=dist(a[:3],b[:3]),dist(b[:3],c[:3])
        u=mul(sub(b,a),1/left)
        v=mul(sub(c,b),1/right)
        # Use only physical XYZ for the turn angle. Interpolate the optional
        # fourth coordinate with the arc to keep bends smooth as layers spread.
        half=atan2(dist(u[:3],v[:3]),sqrt(sum(x*x for x in vadd(u,v)[:3])))
        if half<1e-6:
            path.append(b)
            continue
        w=cos(half)
        # Neighbouring corners split their shared leg. Terminal legs have
        # room for a wider arc since only one end needs trimming.
        trim=min(radius*sin(half)/w,left*(.66 if i==0 else .48),
                 right*(.66 if i==len(pts)-3 else .48))
        start,end=sub(b,mul(u,trim)),vadd(b,mul(v,trim))
        steps=ceil(half*32/pi)
        # A rational quadratic with weight cos(turn/2) follows the exact arc.
        for j in range(steps+1):
            t=j/steps
            f,g,h=(1-t)**2,2*w*t*(1-t),t*t
            path.append(tuple((f*x+g*y+h*z)/(f+g+h) for x,y,z in zip(start,b,end)))
    return path+[pts[-1]]

def tube(pts,r,col,n=12):
    """Sweep shared rings along a sampled 3D path, capping just the two ends."""
    dirs=[unit(sub(b,a)) for a,b in zip(pts,pts[1:])]
    axis=dirs[0]
    u=unit(cross(axis,(0,0,1) if abs(axis[2])<.99 else (0,1,0)))
    circle=[(r*cos(2*pi*i/n),r*sin(2*pi*i/n)) for i in range(n)]
    for k,p in enumerate(pts):
        if k:
            # Transport the frame with the smallest rotation to the new
            # tangent, preventing seams or twisting at changes of bend plane.
            d=unit(vadd(dirs[k-1],dirs[k])) if k<len(dirs) else dirs[-1]
            bisector=unit(vadd(axis,d))
            u=sub(u,mul(bisector,2*sum(x*y for x,y in zip(u,bisector))))
            axis=d
        v=cross(axis,u)
        ring=[vadd(p,vadd(mul(u,x),mul(v,y))) for x,y in circle]
        for i,q in enumerate(ring):
            if k:quad(prev[i-1],prev[i],q,ring[i-1],col)
            else:tri(p,q,ring[i-1],col)
            if k==len(dirs):tri(p,ring[i-1],q,col)
        prev=ring

def perimeter(x,y,w,h,r):
    if not r:return [(x,y),(x+w,y),(x+w,y+h),(x,y+h)]
    return [(x+u+r*cos((j+i/5)*pi/2),y+v+r*sin((j+i/5)*pi/2))
            for j,(u,v) in enumerate([(w-r,h-r),(r,h-r),(r,r),(w-r,r)]) for i in range(6)]
def box(x,y,z,w,h,t,col,r=0):
    if group['net'] is None: bounds.append((group['name'],(x,y,z),(x+w,y+h,z+t)))
    r=min(r,w*.499,h*.499)
    pts=perimeter(x,y,w,h,r)
    for i,p in enumerate(pts):
        q=pts[i-1]
        quad((*q,z),(*p,z),(*p,z+t),(*q,z+t),col)
        tri((x+w/2,y+h/2,z),(*p,z),(*q,z),col)
        tri((x+w/2,y+h/2,z+t),(*q,z+t),(*p,z+t),col)
def ring(x,y,z,r,R,col,down=False,n=24):
    def pt(k,r):return (x+r*cos(k*2*pi/n),y+r*sin(k*2*pi/n),z)
    for i in range(n):
        face=[pt(i,r),pt(i,R),pt(i+1,R),pt(i+1,r)]
        quad(*(face[::-1] if down else face),col)
def board(rect,z,t,col,holes):
    # Partition by row and column. Bridge each bore to its own rectangular cell.
    x,y,w,h=rect
    if group['net'] is None: bounds.append((group['name'],(x,y,z),(x+w,y+h,z+t)))
    rows=defaultdict(list)
    # Group staggered corner holes with the header when the two rows
    # overlap in Y. Retain each bore's true centre within the row.
    key=None
    for a,b,r,R,m in sorted(holes,key=lambda h:h[1]):
        if key is None or b-r>bottom:
            key=b
            bottom=b+r
        bottom=max(bottom,b+r)
        rows[key].append((a,b,r,R,m))
    def split(lo,hi,centers):
        edges=[lo]+[(a+b)/2 for a,b in zip(centers,centers[1:])]+[hi]
        return zip(edges,edges[1:])
    for key,(y1,y2) in zip(sorted(rows),split(y,y+h,sorted(rows))):
        row=sorted(rows[key])
        for (a,b,r,R,m),(x1,x2) in zip(row,split(x,x+w,[c[0] for c in row])):
            assert min(a-x1,x2-a,b-y1,y2-b) >= r
            angles = sorted([i*pi/12 for i in range(-12,12)]+[atan2(v-b,u-a) for u in (x1,x2) for v in (y1,y2)])
            def cell(theta):
                dx,dy=cos(theta),sin(theta)
                f=min(((x2 if dx>0 else x1)-a)/dx if abs(dx)>1e-7 else 1e3,
                      ((y2 if dy>0 else y1)-b)/dy if abs(dy)>1e-7 else 1e3)
                return [(a+d*dx,b+d*dy) for d in (r,f)]
            for j,theta in enumerate(angles):
                p,q=cell(angles[j-1]); u,v=cell(theta)
                quad((*p,z+t),(*q,z+t),(*v,z+t),(*u,z+t),col)
                quad((*u,z),(*v,z),(*q,z),(*p,z),col)
                quad((*u,z),(*p,z),(*p,z+t),(*u,z+t),m)
                if any((abs(q[k]-lim)<1e-6 and abs(v[k]-lim)<1e-6) for k,lim in [(0,x),(0,x+w),(1,y),(1,y+h)]):
                    quad((*q,z),(*v,z),(*v,z+t),(*q,z+t),col)
            ring(a,b,z+t+.012,r,R,m);ring(a,b,z-.012,r,R,m,True)
def cap(x,y,z,w,h,t,c):
    box(x,y,z,w,h,t,steel)
    box(x+w*.2,y,z-.01,w*.6,h,t+.02,c)
def trace(p,q,z,c):
    rod((*p,z),(*q,z),.045,c,6)

part('01   SH1107   /   GME128128-01-IIC',0)
board((0,0,W,H),-1.2,1.2,pcb,[(x,y,1.1,1.53,steel) for x in (2.5,31.5) for y in (2.5,44.5)]
       + [(x,1.5,.45,.82,steel) for x in pinx[:4]])
box(.05,4.8,-2.8,33.9,37.3,1.6,dark,.32)
box(2.57,6.2,-2.83,28.86,28.86,.03,'343b4b',.15)
box(3.57,7.2,-2.85,26.86,26.86,.02,'101e2b')
box(8.2,42.1,-2.35,17.6,1.4,.25,'d58517',.45)
box(12.5,41,-2.38,9,2.6,.29,black,.14)
# Component envelopes estimated from a rear view of the module.
box(11.7,23.35,0,5.15,5.15,1.64,chip,.58)
box(11.89,23.54,1.64,4.77,4.77,.26,'888e93',.85)
box(8.4,13.95,0,4.8,2.55,1.38,chip,.22)
box(9,16.5,0,3.6,1.22,.18,steel)
for i in range(3):box(8.98+i*1.5,12.87,0,.55,1.1,.19,steel)
box(13.9,19.7,0,3,1.8,1.07,chip)
for i in range(5):
    box(14.05+i%3*1.08,19.19+(i//3)*2.27,0,.47,.54,.2,steel)
for j,count in enumerate([7,4,3]):
    for i in range(count):
        cap(14.6+2.35*i,12.3+3.5*j,0,1.68,.95,.61,chip if (i+j)%3 else 'b98d5c')
for x,y in [(6.35,14.3),(6.35,16.7),(6,24),(18.6,24.8),(21,23.7),(23.4,22.8)]:
    cap(x,y,0,1.83,1.03,.82,'c7a36a')
for j,x in enumerate(pinx[:4]):
    path=[(x,1.5),(x,5+j*.5),(x+2+j*.35,7+j*.85),(x+2+j*.35,12)]
    for a,b in zip(path,path[1:]):trace(a,b,.035,'3a85ae')
box(pinx[0]-1.27,.23,0,10.16,2.54,2.54,black,.16)

part('02   GY-521   /   component side toward OLED',1)
board(GY,IMU_Z,IMU_T,imu,[(x,1.5,.49,.87,steel) for x in pinx]+
    [(GY[0]+d,GY[1]+13.2,1.55,1.8,'6691c5') for d in (2.25,18.07)])
box(20.1,5.38,IMU_Z-1,4.1,4.1,1,chip,.12)
for i in range(6):
    for dx in (0,4.1):
        box(19.88+dx,5.91+i*.5,IMU_Z-.5,.38,.23,.48,steel)
    for dy in (0,4.1):
        box(20.75+i*.5,5.18+dy,IMU_Z-.5,.23,.4,.49,steel)
box(13.8,5.74,IMU_Z-1.13,1.86,2.98,1.13,chip)
for x,y in [(16.6,4.25),(16.6,6.05),(16.6,7.85),(16.6,9.65),(25.9,4.4),(25.9,6.5),(26.4,8.4),(25.9,10.1)]:
    cap(x,y,IMU_Z-.65,1.8,.96,.65,chip)
cap(20.2,11.7,IMU_Z-1.8,3.58,1.78,1.8,'eab45e')
for i in range(7):
    trace((pinx[i],2.6),(pinx[i],3.5+i*.19),GT+.03,'3e70b7')
part('04   XIAO ESP32-C6   /   USB right',2)
board((X,Y,21,17.8),XIAO_Z,XIAO_T,'1f252e',[(a,b,.46,.88,brass) for a,b in Xpads.values()])
for x in pinx[1:]:
    for dy in (0,17.09):box(x-.8,Y+dy,XT,1.6,.71,.015,brass)
box(X+3.6,Y+2.86,XT,10.9,12.1,2.04,'a7b1b7',.45)
box(X+3.84,Y+3.11,XT+2.04,10.42,11.6,.06,'eae9de',.4)
# USB receptacle opening to the right.
for dz in (.05,2.94):box(X+14.7,Y+4.42,XT+dz,8.22,8.96,.22,steel,.2)
for dy in (4.42,13.12):box(X+14.7,Y+dy,XT+.22,8.22,.26,2.74,steel)
box(X+14.7,Y+4.66,XT+.26,6.1,8.46,2.69,dark)
box(X+20.8,Y+5.54,XT+1.34,1.8,6.75,.46,'535964',.15)
cap(X+.21,Y+7.18,XT,1.99,5.92,1.43,'e3d8b5')
box(X+.21,Y+3.13,XT,2.76,2.67,.51,silk,.3)
disk(X+1.6,Y+4.48,XT+.51,1.17,.58,brass)
disk(X+1.6,Y+4.48,XT+1.09,.76,.05,'715336')
disk(X+1.6,Y+4.48,XT+1.14,.31,.05,brass)
for dy in (3.1,13.8):
    cap(X+15.48,Y+dy,XT,1.45,.73,.48,'e3d69e')
for i in range(4):
    for j in [-1,1]:
        disk(X+11.25+2.54*i,Y+8.9+j*1.27,XIAO_Z-.03,.58,.03,brass)
bats = [(X+4.8,Y+8.9+s*1.27) for s in [-1,1]] # positive nearer D5
for x,y in bats:box(x-1.22,y-.55,XIAO_Z-.035,2.44,1.1,.035,brass,.2)
for label,(x,y) in SERVICE.items():
    part('04   XIAO   /   '+label+'   /   rear access',2)
    box(x-.81,y-.84,XT,1.62,1.68,.78,steel,.1)
    disk(x,y,XT+.78,.6,.34,black)

# Reserve space for the divider in dry-fit checks. Show the physical part
# only in the case assembly, where its feet and supporting ledges are visible.
bounds.append(('05   Divider clearance',(.03,25.4,2.35),(33.97,47.,3.)))
part('06   LP502030 pack   /   assumed envelope',1.45)
cx,cy,cw,ch=CELL
box(cx,cy,3.1,cw,ch,5.2,'cdd4d9',1.1)
box(cx-.04,cy-.04,3.05,6.77,ch+.08,5.3,'e3a526',.82)
for i in range(9):box(cx+.65,cy+.71+i*2.22,8.35,5.87,.53,.025,'f5c454',.12)
box(cx+7.45,cy+1.33,8.30,cw-8.78,ch-2.66,.055,'f7f5ec',.5)
box(cx+8.6,cy+2.32,8.36,cw-11,.16,.025,'8392a0')
box(cx+8.6,cy+ch-2.4,8.36,cw-11,.16,.025,'8392a0')
part('07   Action button',1.58)
box(*BTN[:2],4.1,*BTN[2:],6.2,chip,.22)
box(.27,16.15,4.23,.2,7.7,5.94,steel,.08)
rod((-2.72,20,7.2),(.27,20,7.2),1.74,black,24)
for y in (17.75,22.25):box(4.32,y-.23,6.99,2.1,.46,.42,steel)
part('08   MSS-22D18G2   /   check pole order',1.58)
# Shou Han drawing, nominal 9.1 x 3.5 x 3.5 body. Short formed terminals.
box(1.35,.38,4.5,9.1,3.22,3.5,'333945',.17)
box(1.35,.1,4.5,9.1,.28,3.5,steel,.12)
box(3.75,.075,5.44,4.3,.07,1.62,black)
for z in (4.55,7.95):
    for x in (3.4,5.9,8.4):
        box(x-.25,3.39,z-.11,.5,1.77,.22,steel)
part('08   Slide actuator   /   nominal OFF',1.58)
group['travel']=2
box(4.15,-1.9,5.5,1.5,1.975,1.5,black,.1)

# Point-to-point through-hole parts. Retain the 8 x 5 insulating base in
# the pocket between the two rear fingers. C1 sits on a piece of foam tape.
SENSE_LAYER=1.58
SENSE = {'C1':(2.,11.8,10.65), 'R2':(5.85,11.8,8.65),
         'R1':(8.79,11.8,8.65), 'R3':(7.32,11.8,11.25)}
part('09   Insulation   /   8 x 5 mm base and tape',SENSE_LAYER)
box(2.,9.3,7.16,8.,5.,.29,'30685f',.22)
box(1.22,10.,7.45,2.21,3.6,1.93,'ece6d8',.16)
box(5.6,9.6,9.85,3.44,4.4,.2,'bb8234',.12)

def turned(x,y,z,profile,n=20):
    """Sweep (distance along Y, radius, finish) stations around an axial part."""
    for offset,r,col in profile:
        rim=[(x+r*cos(2*pi*i/n), y+offset, z+r*sin(2*pi*i/n)) for i in range(n)]
        if col:
            for i,q in enumerate(rim):
                if prev[i-1]!=prev[i]:tri(prev[i-1],q,prev[i],col)
                if rim[i-1]!=q:tri(prev[i-1],rim[i-1],q,col)
        prev=rim

def joint(p):
    # A small tinned splice where two or more leads meet.
    bounds.append((group['name']+' joint',sub(p,(.43,.45,.43)),vadd(p,(.43,.45,.43))))
    turned(*p,[(-.45,0,None),(-.34,.30,steel),(-.14,.43,steel),(.14,.43,steel),
               (.34,.30,steel),(.45,0,steel)],12)

leads=[]
def lead(code,net,pts,r=.275):
    path=bend_path(pts,.86)
    tube(path,r,steel)
    leads.append(dict(label=code+' lead / '+net,part=code,net=net,r=r,
                      p=[(*p,SENSE_LAYER) for p in path]))

# Representative MFR-25 bodies. The fifth band is the 1% tolerance.
blue='62b9dc'
brown,red,orange,black_band='823b22','d83535','ff8b23','161b23'
divider=[red,red,black_band,orange,brown]
def axial(code,label,bands,position=None):
    part(('10' if position else '09')+'   '+code+'   /   '+label+'   /   axial',SENSE_LAYER)
    x,y,z=position or SENSE[code]
    bounds.append((group['name'],(x-1.2,y-3.15,z-1.2),(x+1.2,y+3.15,z+1.2)))
    profile=[(-3.15,0,None),(-3.15,.77,blue),(-3.06,1.03,blue),
             (-2.86,1.2,blue),(-2.29,1.2,blue),(-2.1,1.08,blue)]
    for start,col in zip((-1.94,-1.13,-.32,.49,1.73),bands):
        profile.extend([(start,1.08,blue),(start+.36,1.08,col)])
    profile.extend([(2.1,1.08,blue),(2.29,1.2,blue),(2.86,1.2,blue),
                    (3.06,1.03,blue),(3.15,.77,blue),(3.15,0,blue)])
    turned(x,y,z,profile)
    return (x,y-3.15,z),(x,y+3.15,z)

# Joints are shared anchors for the bare tails, solder and insulated harness.
TAP=(8.79,7.18,8.65)
FEED=(8.79,16.45,8.65)
ADC=(5.85,7.03,8.65)
RETURN=(5.85,16.55,8.65)
DISCHARGE=(7.32,6.94,11.25)
top,bottom=axial('R1','220 kOhm feed',divider)
lead('R1','TAP',[top,TAP])
lead('R1','POS',[bottom,FEED])
joint(TAP)
joint(FEED)
top,bottom=axial('R2','220 kOhm return',divider)
lead('R2','SENSE',[top,ADC])
lead('R2','GND',[bottom,RETURN])
joint(ADC)
joint(RETURN)
top,bottom=axial('R3','1 kOhm discharge',[brown,black_band,black_band,brown,brown])
lead('R3','BLEED',[top,DISCHARGE])
lead('R3','GND',[bottom,(7.32,17.82,11.25),RETURN])
joint(DISCHARGE)

# KEMET C315 size, 2.54 mm pitch. Its two leads arch over the left side
# of R2. Each end meets the corresponding R2 lead directly.
part('09   C1   /   100 nF radial ceramic',SENSE_LAYER)
x,y,z=SENSE['C1']
box(x-1.57,y-1.905,z-1.27,3.14,3.81,2.54,'f5ac35',.72)
for offset,net,end in [(-1.27,'SENSE',ADC),(1.27,'GND',RETURN)]:
    lead('C1',net,[(x+1.57,y+offset,z),(5.28,y+offset,z),
                   (4.93,end[1]-.55 if offset>0 else end[1],z),end],.255)

# Separate series resistor beside the action button. Keep the lower splice
# outside the disc rim so the flexible pigtail can fold up to the lid.
R4=(10.46,18.9,10.65)
DRIVE=(10.46,14.85,10.65)
TONE=(8.,24.,10.65)
top,bottom=axial('R4','1 kOhm piezo',[brown,black_band,black_band,brown,brown],R4)
lead('R4','SOUND',[top,DRIVE])
lead('R4','SOUND',[bottom,(10.46,24.,10.65),TONE])
joint(DRIVE)
joint(TONE)

# 27 x 0.4 mm passive diaphragm on four insulating rim pads. The measured
# thickness includes brass and ceramic but excludes solder and insulation.
# The two solder joints face the inside of the rear lid (Z=13 in V1).
LID_LAYER=3.1
DISC=(19.4,33.45,11.20)
POSITIVE=(13.15,27.65,11.60)
BRASS=(28.45,25.35,11.40)
AUDIO=dict(disc=DISC,radius=13.5,r4=R4,signal=POSITIVE,ground=BRASS,layer=LID_LAYER)
# The clearance checker also uses these physical bounds, including rim pads.
diaphragm=[]
def piezo_disk(x,y,z,r,h,col,n=24):
    diaphragm.append((group['name'],(x,y,z),(r,z+h)))
    disk(x,y,z,r,h,col,n)
part('10   Piezo   /   27 x 0.4 mm diaphragm and insulated backing',LID_LAYER)
x,y,z=DISC
piezo_disk(x,y,z-.10,AUDIO['radius'],.1,'c48927',96)  # smooth insulating film toward pack
piezo_disk(x,y,z,AUDIO['radius'],.20,'d9ab4e',96)
piezo_disk(x,y,z+.20,9.8,.18,'f1e7ce',80)
piezo_disk(x,y,z+.38,9.25,.02,'c5cbd1',80)
for pos in (POSITIVE,BRASS):
    joint(vadd(pos,(0,0,.26)))
part('10   Piezo   /   1.4 mm insulating rim pads',LID_LAYER)
for dx,dy in [(12,0),(0,12),(-12,0),(0,-12)]:
    piezo_disk(x+dx,y+dy,z+.2,1.14,1.4,'3a4e54')

routes=[]
def wire(name,net,pts,r=.27,*,bend=1.8):
    # Each vertex has an assembly layer, used only by the exploded viewer.
    part(name,0,net)
    path=bend_path(pts,bend)
    xyz=[p[:3] for p in path]
    routes.append(dict(label=name,net=net,via=pts,p=path,r=r,
                       mm=round(sum(dist(a,b) for a,b in zip(xyz,xyz[1:])),1)))
    tube(xyz,r,colors[net])
for i,s in enumerate(ITAGS[:4]):
    x=pinx[i]
    wire('Header   /   '+s,s,[(x,1.5,0,0),(x,1.5,GT+.94,1)],.32)
    disk(x,1.5,GT+.015,.64,.34,steel)
for sig,pin in [('SCL','D5'),('SDA','D4')]:
    x=Ipads[sig][0]
    wire(sig+' to '+pin,sig,[(x,1.5,GT+.62,1),(x,2.4,GT+.62,1),
        (x,Y-.83,XT+.61,2),(x,TOP,XT+.61,2),(x,TOP,XT,2)])
# Pole B common is downstream. Its OFF contact discharges VCC via R3.
wire('3V3 to B ON','VCC',[(*Xpads['3V3'],XIAO_Z,2),(*Xpads['3V3'],GT+.58,1),
     (25.89,18.5,GT+.58,1),(13.69,6.3,GT+.58,1),(9.7,6.3,6.23,1.5),
     (8.4,6.3,7.53,1.58),(8.4,5.07,7.95,1.58)],.32)
wire('B common to VCC','VCC',[(13.19,1.5,6.01,1),(13.19,2.92,6.01,1),
     (11.84,2.92,6.01,1),(10.84,5.07,9.1,1.58),(7.,5.07,9.1,1.58),
     (5.9,5.07,7.95,1.58)],.32)
wire('GND to GND','GND',[(15.73,1.5,GT+.61,1),(15.73,4.42,GT+.61,1),
     (28.43,17.12,GT+.61,1),(28.43,BOT,GT+.61,1),(28.43,BOT,XIAO_Z,2)])
# D1 is a high-impedance, active-HIGH input in this wiring revision.
wire('D1 to B common','WAKE',[(*Xpads['D1'],XT,2),(*Xpads['D1'],9.37,2),
     (26.11,3.98,10.,2),(7.3,3.98,10.,1.58),(5.9,3.98,9.5,1.58),
     (5.9,4.16,8.06,1.58)],.22)
wire('B OFF to R3','BLEED',[(3.4,4.65,8.06,1.58),(4.22,4.65,9.05,1.58),
     (4.22,6.94,11.25,1.58),(*DISCHARGE,1.58)],.21)
wire('Sensing return to button GND','GND',[(*RETURN,1.58),(7.99,16.55,8.65,1.58),
     (8.06,21.5,8.65,1.58),(6.25,22.25,8.65,1.58),(5.42,22.25,7.2,1.58)],.22)
# Rise outside the XIAO stop before crossing the BAT− lead.
wire('BAT+ to R1','POS',[(16.85,13.03,XIAO_Z,2),(16.85,13.03,6.52,2),
     (14.92,13.45,6.52,2),(10.75,13.5,6.52,1.58),(10.75,14.7,7.42,1.58),
     (10.75,16.45,8.65,1.58),
     (*FEED,1.58)],.22)
wire('R1 to A ON','TAP',[(8.4,5.07,4.55,1.58),(8.4,7.61,4.55,1.58),
     (8.79,7.44,7.26,1.58),(*TAP,1.58)],.21)
wire('A common to C1 and R2','SENSE',[(5.9,5.07,4.55,1.58),(5.9,7.03,4.55,1.58),
     (*ADC,1.58)],.21)
wire('D0 to C1 and R2','SENSE',[(*Xpads['D0'],XIAO_Z,2),(*Xpads['D0'],6.79,2),
     (28.65,8.6,6.79,2),(11.72,8.6,6.79,1.58),(10.93,8.6,6.79,1.58),
     (10.14,7.86,9.7,1.58),(7.7,6.74,9.7,1.58),(*ADC,1.58)],.22)
wire('Button to D8','KEY',[(6.4,17.75,7.2,1.58),(10.2,17.75,7.2,1.58),
     (12.6,20.15,6.47,2),(16.9,20.15,6.47,2),(*Xpads['D8'],6.47,2),(*Xpads['D8'],XIAO_Z,2)],.35)
wire('Button return','GND',[(6.4,22.25,7.2,1.58),(8.15,24,7.2,1.58),(27.25,24,7.2,2),
     (28.43,23.13,XT+.6,2),(28.43,BOT,XT+.64,2),(28.43,BOT,XT,2)],.35)
wire('D7 to R4','SOUND',[(*Xpads['D7'],XT,2),(*Xpads['D7'],10.65,2),
     (12.68,BOT,10.65,2),(12.68,14.85,10.65,1.58),(*DRIVE,1.58)],.22)
wire('R4 to piezo centre','SOUND',[(*TONE,1.58),(8.,24.,12.18,LID_LAYER),
     (*POSITIVE[:2],12.18,LID_LAYER),(*POSITIVE,LID_LAYER)],.22)
wire('Piezo brass to GND','GND',[(*Xpads['GND'],XT,2),(28.43,20.28,9.1,2),
     (28.43,20.65,12.18,LID_LAYER),(*BRASS[:2],12.18,LID_LAYER),(*BRASS,LID_LAYER)],.22)
# Hardwired flexible leads. Retain strain relief and slack at the cell.
wire('Pack positive to BAT+','POS',[(cx,28.6,6.72,1.45),(-.45,26.9,6.72,1.45),
     (-.45,24.8,3.18,1.43),(-.45,13.45,3.18,1.43),(1.65,11.35,3.18,1.43),
     (2.88,10.12,5.9,1.43),(9.62,10.12,6.52,1.43),(11.73,12.23,6.52,2),
     (bats[0][0],12.23,6.52,2),(bats[0][0],12.23,XIAO_Z,2)],.39)
wire('Pack negative to BAT−','NEG',[(cx,27.33,5.08,1.45),(.53,26.28,4.22,1.45),
     (.72,24.4,3.13,1.43),(.72,14.51,3.13,1.43),(2.31,12.92,5.32,1.43),
     (6.9,12.92,6.5,1.43),(9.15,15.17,6.5,1.43),(bats[1][0],15.17,6.5,2),
     (*bats[1],XIAO_Z,2)],.39)


def round_scene():
    """Independent concept model. The OLED stack and printable case stay intact."""
    global groups, routes, colors, bounds
    stored = groups, routes, colors, bounds
    # Keep the same XIAO, motion sensor, controls and cell so the two
    # studies compare directly. The TFT lacks the OLED's shared posts.
    groups = {key:g for key,g in groups.items() if not key.startswith(('01 ', 'Header'))}
    routes = [r for r in routes if not r['label'].startswith('Header')]
    bounds = [b for b in bounds if not b[0].startswith('01 ')]
    colors = dict(colors, CLOCK='7358bf', DATA='2168bd', RESET='c07812', DC='b4447a', CS='007866')
    try:
        return draw_round()
    finally:
        groups, routes, colors, bounds = stored


def draw_round():
    # Illustrative 38 mm carrier, 32.5 mm active circle and short solder tails.
    # Read signal names on the real PCB before routing. Order differs by vendor.
    part('01   GC9A01   /   38 mm example carrier',0)
    disk(17,20,-1.2,19,1.2,'174d7d',96)
    disk(17,20,-2.82,17.9,1.62,'101c26',96)
    ring(17,20,-2.84,17.43,17.73,'8ca7ad',True,96)
    disk(17,20,-2.89,16.256,.07,'102830',96)
    # Reference graphics show the central square and available outer ring.
    part('01   Display test pattern   /   128 px center',0)
    radius=16.256
    edge=radius*128/240
    for i in range(60):
        a=2*pi*i/60
        def point(r):
            return (17+cos(a)*r,20+sin(a)*r,-2.91)
        rod(point(15.28),point(13.95 if i%5 == 0 else 14.7),
            .145 if i%5 == 0 else .072,'f9ab56' if i%5 == 0 else '42a894',6)
    for sign in (-1,1):
        rod((17-edge,20+sign*edge,-2.92),(17+edge,20+sign*edge,-2.92),.1,'7fc9c0',6)
        rod((17+sign*edge,20-edge,-2.92),(17+sign*edge,20+edge,-2.92),.1,'7fc9c0',6)
    part('01   Seven solder pads   /   illustrative order',0)
    names=['GND','VCC','CLOCK','DATA','RESET','DC','CS']
    tft={k:(round(17+PITCH*(i-3),3),4.8) for i,k in enumerate(names)}
    for x,y in tft.values():
        disk(x,y,0,.92,.06,brass)
        disk(x,y,.06,.55,.38,steel)
    for i in range(5):
        cap(8.3+i*3.4,26.2,0,1.8,.9,.65,'e3bc73' if i%2 else chip)
    box(13.2,32.2,0,7.6,4.35,.37,'bb813e',.32)
    box(12.6,31.1,.35,8.8,1.6,.86,black,.16)
    part('02   GY-521   /   independent solder points',1)
    for sig in ITAGS[:4]:
        x,y=Ipads[sig]
        disk(x,y,IMU_Z,.42,IMU_T,steel)
        disk(x,y,GT,.61,.63,steel)
    # Join switched power and ground at the IMU pads. Keep the buses isolated.
    for net in ('GND','VCC'):
        x,y=tft[net]
        via=3.4 if net=='GND' else 2.4
        wire('TFT '+net+' to GY-521 '+net,net,[(x,y,.44,0),(x,y,via,0),
             (*Ipads[net],via,1),(*Ipads[net],IMU_Z,1)],.24)
    # Bottom edge of XIAO, crossing below the IMU. D7 stays on audio.
    for net,pin,z,bend in [('CLOCK','D9',.94,8),('DATA','D10',.94,8)]:
        x,y=tft[net]
        a,b=Xpads[pin]
        wire('TFT '+net+' to '+pin,net,[(x,y,.44,0),(x,y,z,0),(x,bend,z,0),
             (a,bend+abs(a-x),z,0),(a,b,z,0),(a,b,XIAO_Z,2)],.22)
    # Top edge of XIAO. Route around the free edge of the IMU. Leave
    # the USB-C receptacle, RESET/BOOT and D0 battery tap clear.
    for net,pin,via,z in [('CS','D3',-.6,6.18),('RESET','D2',-1.7,7.11),('DC','D6',-.6,7.35)]:
        x,y=tft[net]
        a,b=Xpads[pin]
        wire('TFT '+net+' to '+pin,net,[(x,y,.44,0),(x,y,1.03,0),(x,via,1.03,0),
             (x,via,z,1),(a,via,z,1),(a,2.4,z,1),(a,4.17,XT+.61,2),
             (a,b,XT+.61,2),(a,b,XT,2)],.22)
    return make_glb(), dict(bats=bats,xpads=Xpads,ipads=Ipads,tpads=tft,sense=SENSE,leads=leads,
                            routes=routes,colors=colors,audio=AUDIO), bounds


def make_glb():
    # glTF uses metres, +Y up. Model on XZ with the display facing down.
    doc=dict(asset=dict(version='2.0',generator='ESPKeychain / design/build.py'),
        scene=0,scenes=[dict(nodes=[])],nodes=[],meshes=[],materials=[],buffers=[],
        bufferViews=[],accessors=[])
    data=bytearray()
    def linear(c):return (c/12.92 if c<=.04045 else ((c+.055)/1.055)**2.4)
    mats={}
    def material(col):
        if col not in mats:
            mats[col]=len(mats)
            rgb=[linear(a/255) for a in bytes.fromhex(col)]
            doc['materials'].append(dict(name=col,doubleSided=True,
                pbrMetallicRoughness=dict(baseColorFactor=rgb+[1],metallicFactor=.36 if col in (brass,steel) else .04,roughnessFactor=.49)))
        return mats[col]
    for i,(name,g) in enumerate(groups.items()):
        prim=[]
        origin=tuple((min(v)+max(v))*.5 for v in zip(*(p for ps in g['mesh'].values() for p in ps)))
        def m(p):return (p[0]/1000,p[2]/1000,p[1]/1000)
        for col,verts in g['mesh'].items():
            coords=[m(sub(v,origin)) for v in verts]
            start=len(data)
            for xyz in coords:data.extend(struct.pack('<3f',*xyz))
            # Bounds are the actual single-precision extrema.
            axes=list(zip(*struct.iter_unpack('<3f',data[start:])))
            k=len(doc['accessors'])
            doc['bufferViews'].append(dict(buffer=0,byteOffset=start,byteLength=len(data)-start,target=34962))
            doc['accessors'].append(dict(bufferView=k,componentType=5126,count=len(coords),
                type='VEC3',min=list(map(min,axes)),max=list(map(max,axes))))
            prim.append(dict(attributes=dict(POSITION=k),material=material(col)))
        doc['meshes'].append(dict(name=name,primitives=prim))
        extras=dict(layer=g['layer'],net=g['net'])
        if 'travel' in g:extras['travel_mm']=g['travel']
        doc['nodes'].append(dict(mesh=i,name=name,translation=m(sub(origin,(17,23.5,0))),extras=extras))
        doc['scenes'][0]['nodes'].append(i)
    doc['buffers']=[dict(byteLength=len(data))]
    js=json.dumps(doc,separators=(',',':')).encode()
    js+=b' '*(-len(js)%4)
    return (struct.pack('<4sIII4s',b'glTF',2,28+len(js)+len(data),len(js),b'JSON')+js
            +struct.pack('<I4s',len(data),b'BIN\0')+data)

def bundle_firmware():
    """Include the entire Arduino sketch, with its folder name intact."""
    sketch = OUT / 'firmware' / 'ESPKeychain'
    with zipfile.ZipFile(sketch.with_suffix('.zip'), 'w') as archive:
        for path in sorted(sketch.rglob('*')):
            if (path.suffix in ('.ino', '.cpp', '.h', '.csv') or path.name == 'Font-Licenses.txt') and path.is_file():
                entry = zipfile.ZipInfo(path.relative_to(sketch.parent).as_posix())
                entry.external_attr = 0o100644 << 16
                archive.writestr(entry, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)


if __name__=='__main__':
    from print_sheet import render
    bundle_firmware()
    glb=make_glb()
    (OUT/'ESPKeychain.glb').write_bytes(glb)
    round_glb,round_data,_=round_scene()
    (OUT/'ESPKeychain-round.glb').write_bytes(round_glb)
    scene=dict(xiao=[X,Y,21,17.8],gyro=GY,cell=CELL,key=BTN,slide=SW,xpads=Xpads,ipads=Ipads,
               bats=bats,service=SERVICE,routes=routes,colors=colors,sense=SENSE,leads=leads,audio=AUDIO)
    images = OUT/'docs'/'images'
    images.mkdir(parents=True, exist_ok=True)
    (images/'wiring.svg').write_text(render(scene, wiring_only=True))
    for local,target in [('viewer.html','Wiring.html'),('print.html','Fit-check.html')]:
        html=(HERE/(local+'.in')).read_text()
        if target=='Fit-check.html':
            html=html.replace('/*SHEET*/',render(scene))
        else:
            html=html.replace('/*ROUNDSCENE*/',json.dumps(round_data,ensure_ascii=False,separators=(',',':')))
            html=html.replace('/*ROUNDGLB*/',base64.b64encode(round_glb).decode())
            for token, name in [('PREVIEW','Sand-preview'),('GAMES','Games'),('MAZE','Labyrinth-preview')]:
                preview = (OUT/'firmware'/(name+'.png')).read_bytes()
                html=html.replace(f'/*{token}*/',base64.b64encode(preview).decode())
        html=html.replace('/*SCENE*/',json.dumps(scene,ensure_ascii=False,separators=(',',':')))
        html=html.replace('/*GLB*/',base64.b64encode(glb).decode())
        (OUT/target).write_text(html)
        # Existing bookmarks in design/ must work offline, even in a viewer
        # that blocks file-to-file redirects. Resolve links from the project root.
        (HERE/local).write_text(html.replace('<html lang="en">','<html lang="en">\n<base href="../">',1))
    print('GLB',len(glb),'bytes /', len(groups),'named parts and wires')
    for r in routes:print(r['label'],r['mm'])
