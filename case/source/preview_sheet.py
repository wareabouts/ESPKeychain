"""True-scale US Letter bench sheet. No fonts, downloads or packages required."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import case as c

board = c.board
GLASS = -2.85  # Front of the active surface in design/build.py
INK, TEAL, MID = '173744', '096A63', '455E65'
ORANGE, GOLD, PALE = 'B54E19', 'FBE3CC', 'E9F4F1'
GRAY, TINT, WHITE = 'AEBFC0', 'F2F5F4', 'FFFFFF'
MM = 72 / 25.4
DEPTH = c.BACK - c.FRONT
ops = []


def rgb(code):
    return ' '.join(f'{b/255:.4f}' for b in bytes.fromhex(code))


def path(points, color=INK, w=.22, fill=None, dash=False, close=False):
    cmd = ['q', f'{rgb(color)} RG {w:.3f} w']
    if fill:
        cmd.append(f'{rgb(fill)} rg')
    if dash:
        cmd.append('[1.1 .68] 0 d')
    cmd += [f'{x:.5f} {y:.5f} {"l" if i else "m"}' for i, (x,y) in enumerate(points)]
    if close:
        cmd.append('h')
    cmd.append('B Q' if fill else 'S Q')
    ops.append(' '.join(cmd))


def box(x,y,width,height,color=INK,w=.22,fill=None,r=0,dash=False):
    path(c.rect(x,y,x+width,y+height,r), color, w, fill, dash, True)


def ring(x,y,r,color=INK,w=.22,fill=None):
    from solid import circle
    path(circle(x,y,r),color,w,fill,close=True)


def target(x,y,r=1.45):
    for i in (-1,1):
        path([(x+r*i,y),(x,y),(x,y+r*i)],ORANGE,.21)
    ring(x,y,.34,ORANGE,.14,WHITE)


def text(x,y,s,size=9,color=INK,font='R'):
    s = s.replace('\\','\\\\').replace('(','\\(').replace(')','\\)')
    ops.append(f'BT /{font} {size/MM:.5f} Tf {rgb(color)} rg 1 0 0 -1 {x:.4f} {y:.4f} Tm ({s}) Tj ET')


def lines(x,y,bodies,size=9,step=4.25):
    for i,s in enumerate(bodies):
        text(x,y+step*i,s,size,MID)


def label(x,y,s):
    text(x,y,s,8,TEAL,'B')


def line(y):
    path([(14,y),(201.9,y)],GRAY,.22)


def case_face(x,y,front):
    box(x,y,c.SIDE,c.SIDE,INK,.32,WHITE,c.CORNER)
    def xy(a,b):
        return x+(c.R-a if front else a-c.L), y+b-c.T
    def rect_at(rect,edge=TEAL,fill=PALE,r=.24,w=.21):
        a,b,l,h=rect
        box(*xy(a+l if front else a,b),l,h,edge,w,fill,r)
    # Left/right reversal is relative to the rear-view board datum.
    bx,by=xy(board.W if front else 0,0)
    box(bx,by,board.W,board.H,MID,.21,TINT,dash=True)
    for u in (2.5,31.5):
        for v in (2.5,44.5):
            ring(*xy(u,v),1.1,MID,.18,WHITE)
    for u in board.pinx[:4]:
        ring(*xy(u,1.5),.43,MID,.18)
    ring(*xy(*c.EYE),2.2,INK,.3)
    rect_at((c.L-1.15,c.KEY_Y-c.ACTION_R,1.15,c.ACTION_R*2),ORANGE,GOLD)
    if front:
        rect_at((.05,4.8,33.9,37.3),GRAY,WHITE)
        a,b=xy(c.PIXEL_X,c.PIXEL_Y)
        g=c.WINDOW/2
        box(a-g,b-g,c.WINDOW,c.WINDOW,TEAL,.28)
        path([(a-g-1,b),(a-g+1,b)],TEAL)
        path([(a+g-1,b),(a+g+1,b)],TEAL)
        path([(a,b-g-1),(a,b-g+1)],TEAL)
        path([(a,b+g-1),(a,b+g+1)],TEAL)
        text(a-9.5,b-.6,f'{c.WINDOW:.2f} square',8.1,TEAL,'B')
        text(a-8.7,b+3.2,'Active pixels',8,MID)
        return
    for u,v in c.SCREWS:
        ring(*xy(u,v),c.HEAD/2,GRAY,.18)
        ring(*xy(u,v),c.SHANK/2,MID,.18)
    rect_at(board.GY,MID,'DEE8EB')
    rect_at(board.CELL,TEAL,PALE,1)
    text(*xy(12.9,37.2),'LiPo',8,TEAL,'B')
    rect_at((board.X,board.Y,21,17.8),TEAL,'DCECE8')
    text(*xy(16.7,14.8),'XIAO',7.5,TEAL,'B')
    rect_at(board.SW,ORANGE,GOLD)
    rect_at(board.BTN,ORANGE,GOLD)
    rect_at((-2.72,c.KEY_Y-1.74,2.99,3.48),ORANGE,GOLD)
    rect_at((board.X+14.7,c.USB_Y-4.48,8.22,8.96),MID,WHITE)
    for name,(u,v) in board.SERVICE.items():
        ring(*xy(u,v),1.46,TEAL,.22,WHITE)
        target(*xy(u,v),1.05)
        text(*xy(u-4.3,v+.8),name[0],6.6,TEAL,'B')
    target(*xy(c.SLIDE_X,1.85))
    target(*xy(2.4,c.KEY_Y))
    target(*xy(board.X+14.7+8.22/2,c.USB_Y))
    path([xy(c.SLIDE_X,c.T),xy(c.SLIDE_X,.1)],ORANGE,.2, dash=True)
    path([xy(c.L,c.KEY_Y),xy(-2.72,c.KEY_Y)],ORANGE,.2,dash=True)
    path([xy(board.X+22.92,c.USB_Y),xy(c.R,c.USB_Y)],ORANGE,.2,dash=True)


def profile(x,y,which):
    # Each edge is viewed from outside, oriented with the glass below.
    # The left edge therefore has its PCB top on the right.
    top=which=='slide'
    rev=which!='button'
    left=x+(-c.L if top else -c.T)
    right=left+(board.W if top else board.H)
    box(x,y,c.SIDE,DEPTH,INK,.3,WHITE,.8)
    box(left,y+c.BACK,right-left,1.2,MID,.18,TINT)
    path([(x,y+c.BACK-c.SEAM),(x+c.SIDE,y+c.BACK-c.SEAM)],GRAY,.15,dash=True)
    gy=y+c.BACK-GLASS
    path([(x-1.1,gy),(x+c.SIDE+1.1,gy)],TEAL,.26)
    origin=right if rev else left
    path([(origin,y+c.BACK-1.5),(origin,gy+.1)],TEAL,.28)
    path([(origin-1,gy+4),(origin,gy+2.4),(origin+1,gy+4)],TEAL,.14,TEAL,close=True)
    if top:
        a,b=right-c.SLIDE_X,y+c.BACK-c.SLIDE_Z
        box(a-2.82,b-1.4,5.64,2.8,ORANGE,.25,GOLD,.42)
        for dx in [-1,1]:
            box(a+dx-.75,b-.75,1.5,1.5,MID,.14,WHITE)
    elif which=='usb':
        a,b=right-c.USB_Y,y+c.BACK-c.USB_Z
        box(a-7.55,b-3.85,15.1,7.7,ORANGE,.25,GOLD,.86)
        box(a-4.48,b-1.56,8.96,3.12,MID,.18,WHITE,.4)
    else:
        a,b=left+c.KEY_Y,y+c.BACK-c.KEY_Z
        ring(a,b,c.ACTION_R+c.GUIDE_GAP,ORANGE,.25,GOLD)
        ring(a,b,1.74,MID,.18,WHITE)
    target(a,b,1.2)


def sheet():
    ops.clear()
    ops.append(f'q {MM:.10f} 0 0 {-MM:.10f} 0 792 cm 1 j')
    ops.append('q 1 g 0 0 215.9 279.4 re f Q')
    label(14,13,'ESPKEYCHAIN    /    FIRST FIT                                     ALL DIMENSIONS IN mm')
    text(14,23,'Case fit check',23,INK,'B')
    text(14,30,'Print at actual size (100%). Turn off page scaling. Measure the bar before comparing parts.',9.5,MID)
    start=151
    text(start,13,'50 mm',9,INK,'B')
    for i in range(10):
        box(start+i*5,17.5,5,2.4,INK,.13,INK if i%2==0 else WHITE)
    for i in range(6):
        xx=start+10*i
        path([(xx,16.4),(xx,20.7)],INK,.13)
        text(xx-(1.3 if i else .6),24,str(i*10),7,MID)
    line(36)
    label(17,44,'01    FRONT   /   SCREEN UP')
    label(82,44,'02    REAR   /   USB-C AT RIGHT')
    case_face(17,49,True)
    case_face(82,49,False)
    text(17,106,'Square shell   %.1f × %.1f'%(c.SIDE,c.SIDE),9,INK,'B')
    text(82,106,'OLED board   34 × 47',9,INK,'B')
    text(145,44,'Match the header first',11,INK,'B')
    lines(145,51,['Keep the four display pins at the', 'top. The dashed line marks the', 'board in both views. The rear', 'reverses left and right.'])
    text(145,73,'Check the mask',10,INK,'B')
    lines(145,79,['Cut the inner square from the', 'front drawing. Align the four', 'mounting holes over the panel.', 'Check the lit edges against the', 'paper opening.'])
    line(112)
    for x,code,title in [(17,'usb','03    LEFT   /   USB-C'),(82,'button','04    RIGHT   /   BUTTON'),(147,'slide','05    TOP   /   SLIDE')]:
        label(x,120,title)
        profile(x,125,code)
    text(14,154,'View each edge from outside with the screen facing down. Measure from the board edge marked by the triangle.',9,MID)
    path([(14,160),(20,160)],TEAL,.36)
    text(22,161,'Glass face',8.6,TEAL,'B')
    box(55,158.5,5,2.7,ORANGE,.2,GOLD,.3)
    text(62,161,'Opening at its narrowest',8.6,ORANGE,'B')
    target(123,160)
    text(126,161,'Center to measure',8.6,ORANGE,'B')
    box(165,158.5,5,2.7,MID,.17,WHITE,.3)
    text(172,161,'Hardware',8.6,MID,'B')
    line(167)
    text(14,176,'Measure the assembled stack',14,INK,'B')
    text(14,182,'These are estimates from the wiring model. Measure to each center from the board edge and the front of the glass.',9,MID)
    box(14,187,187.9,8,PALE,.1,PALE)
    for x,title in [(16,'Feature'),(46,'Along the OLED board'),(106,'Behind glass'),(138,'Opening'),(168,'Your readings')]:
        text(x,192.4,title,8.4,TEAL,'B')
    rows=[
        ('USB-C',f'{c.USB_Y:.2f} from top',f'{c.USB_Z-GLASS:.2f}','15.1 × 7.7'),
        ('Button',f'{c.KEY_Y:.2f} from top',f'{c.KEY_Z-GLASS:.2f}',f'Ø{(c.ACTION_R+c.GUIDE_GAP)*2:.2f}'),
        ('Slide midpoint',f'{c.SLIDE_X:.2f} from right of front',f'{c.SLIDE_Z-GLASS:.2f}','5.64 × 2.8'),
        ('Pixels',f'{board.W-c.PIXEL_X:g} from left, {c.PIXEL_Y:.2f} from top','On glass',f'{c.WINDOW:g} sq.')]
    for name,(u,v) in board.SERVICE.items():
        rows.append((name.title()+' ('+name[0]+')',f'{u:.2f} from rear left, {v:g} from top',f'{board.XT+1.12-GLASS:.2f}','Ø2.92'))
    for i,row in enumerate(rows):
        baseline=201.2+i*8.2
        for col,(x,s) in enumerate(zip((16,46,106,138),row)):
            text(x,baseline,s,8.8,INK,'B' if not col else 'R')
        path([(168,baseline+.3),(199,baseline+.3)],MID,.14)
        path([(14,baseline+2.4),(201.9,baseline+2.4)],GRAY,.12)
    text(14,253,'Also check the overall depth',10,INK,'B')
    lines(14,259,[f'Allow for solder and wires. The model measures {board.XT+3.16-GLASS:.2f} from the glass to the back of the USB socket. If your parts differ,',
                  'mark the offsets above and adjust the case before printing. The paper guide cannot confirm internal clearances.'],9)
    ops.append('Q')
    return '\n'.join(ops).encode('cp1252')


def make_pdf():
    stream=sheet()
    objects=[
        b'<< /Type /Catalog /Pages 2 0 R /ViewerPreferences << /PrintScaling /None >> >>',
        b'<< /Type /Pages /Kids [3 0 R] /Count 1 >>',
        b'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /R 4 0 R /B 5 0 R >> >> /Contents 6 0 R >>',
        b'<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>',
        b'<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>',
        b'<< /Length %d >>\nstream\n'%len(stream)+stream+b'\nendstream',
        b'<< /Title (ESPKeychain - Case fit check) >>']
    out=bytearray(b'%PDF-1.6\n%\xe2\xe3\xcf\xd3\n')
    offsets=[]
    for i,obj in enumerate(objects,1):
        offsets.append(len(out))
        out+=b'%d 0 obj\n'%i+obj+b'\nendobj\n'
    start=len(out)
    out+=b'xref\n0 8\n0000000000 65535 f \n'
    for n in offsets:
        out+=b'%010d 00000 n \n'%n
    out+=b'trailer\n<< /Size 8 /Root 1 0 R /Info 7 0 R >>\nstartxref\n%d\n%%%%EOF\n'%start
    return bytes(out)


if __name__=='__main__':
    (c.OUT / 'Fit-sheet.pdf').write_bytes(make_pdf())
