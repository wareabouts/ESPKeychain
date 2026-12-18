"""Render one static 180 × 246 mm bench drawing with a 1:1 strip."""
from html import escape

INK = '#18343c'
MID = '#4a6069'
BLUE = '#285984'
TEAL = '#006c61'
PAPER = '#ffffff'
WIRE = dict(VCC='#d45731', GND='#38465c', SDA='#00857a', SCL='#b47700',
            POS='#b82a42', NEG='#302c38', KEY='#8446ba', WAKE='#116cbd',
            SENSE='#00786b', TAP='#b54a21', BLEED='#5966bc')


def render(scene, *, wiring_only=False):
    out = []
    add = out.append

    def text(x, y, label, size=3, align='start', color=INK, weight=400):
        add(f'<text x="{x:g}" y="{y:g}" font-size="{size:g}" text-anchor="{align}" '
            f'fill="{color}" font-weight="{weight}">{escape(label)}</text>')

    def rect(coords, fill=PAPER, stroke=INK, width=.12, rad=0):
        x, y, w, h = coords
        add(f'<rect x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" rx="{rad:g}" '
            f'fill="{fill}" stroke="{stroke}" stroke-width="{width:g}"/>')

    def circle(x, y, r, color, width=.15):
        add(f'<circle cx="{x:g}" cy="{y:g}" r="{r:g}" fill="white" stroke="{color}" stroke-width="{width:g}"/>')

    def path(points, color, width, dashed=False):
        pts = ' '.join(f'{p[0]:g},{p[1]:g}' for p in points)
        dash = 'stroke-dasharray=".61 .38"' if dashed else ''
        add(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{width:g}" '
            f'stroke-linecap="round" stroke-linejoin="round" {dash}/>')

    def group(x, y, scale=1):
        add(f'<g transform="translate({x:g},{y:g}) scale({scale:g})">')

    def pin_row(gyro, labels=False):
        for k, (x, y) in (scene['ipads'] if gyro else scene['xpads']).items():
            code = k if gyro else dict(D5='SCL', D4='SDA', D1='WAKE', D0='SENSE', GND='GND', D8='KEY', **{'3V3':'VCC'}).get(k)
            used = code in WIRE
            if labels:
                offset = -2.06 if gyro else 1.86 if y < 10 else -1.07
                if not gyro:
                    rect((x-1.18,y+offset-.83,2.36,1.02),'#eef4f1','none',0)
                text(x, y+offset, k, .88 if len(k) < 4 else .77, 'middle',
                     INK if used else MID, 700 if used else 400)
            circle(x, y, .48, WIRE.get(code, MID), .29 if used and labels else .12)

    def assembly(large=False):
        rect((0, 0, 34, 47), '#f5f8fa', BLUE, .18)
        for x in [2.5,31.5]:
            for y in [2.5,44.5]:
                circle(x,y,1.1,MID)
        rect(scene['gyro'], '#dde9f6', BLUE)
        rect(scene['xiao'], '#eef4f1', TEAL, .17, .55)
        rect((30,9.42,5.77,8.96), '#dae2e4', MID, .12, .25)
        rect(scene['slide'], '#d2dcdd', INK, .13, .25)
        rect((4.15,-1.9,1.5,2.04),MID)
        rect(scene['key'], '#d2dcdd', INK, .13, .25)
        rect((-2.72,18.24,3.1,3.52),MID)
        rect(scene['cell'], '#fcf5e6', '#a17c39', .14, .92)
        rect((1.35,26,4.3,20.5),'#f1d7a3','#a17c39',.11,.92)
        text(19.5,35.7,'LP502030',1.9,'middle',INK,700)
        text(19.5,38.8,'32.3 × 20.5 mm' if large else '250 mAh',1.55,'middle',MID)
        if large:
            text(19.5,41.15,'Assumed pack envelope',1.1,'middle',MID)
            text(19.5,31,'Smooth divider underneath',1.18,'middle',MID)
            text(2.6,20.4,'KEY',1.02,'middle',INK,700)
            text(32.89,14.3,'USB-C',1.26,'middle',INK,700)
            text(22.5,4.65,'GY-521',1.04,'middle',BLUE,700)
            text(26.65,10.75,'XIAO',1.32,'middle',TEAL,700)
            for y in (17.75,22.25):
                path([(4.4,y),(6.4,y)], MID, .44)
            routes = sorted(scene['routes'], key=lambda r:r['net'] in ('SENSE','BLEED','TAP') or r['label']=='3V3 to B ON')
            for route in routes:
                if route['label'].startswith('Header'):
                    continue
                p = list(route['p'])
                # Slightly fan out the leads on paper to distinguish the two rows.
                if route['label']=='3V3 to B ON':
                    p[-3:]=[(10,6.7),(10,5.07)]
                if route['label']=='D1 to B common':
                    p[-4:]=[(25.25,3.05),(8,3.05),(8,5.07)]
                if route['label']=='B OFF to R3':
                    p=[(6,5.07),(6,6.1),(3,9.1),(3,12.1)]
                if route['label']=='B common to VCC':
                    p=[p[0],(11.55,1.5),(11.55,5.86),(8,5.86),(8,5.07)]
                if route['label']=='R1 to A ON':
                    p=[(4,5.07),(4,6.95),(7.8,6.95),(9,8.15),(9,12.1)]
                if route['label']=='A common to C1 and R2':
                    p=[(2,5.07),(2,6.72),(5,9.72),(5,12.1)]
                if route['label']=='D0 to C1 and R2':
                    p=[p[0],(29.7,7.44),(29.7,8.55),(29.1,9.15),(7.6,9.15),(7,9.75),(7,12.1)]
                if route['label']=='Pack positive to BAT+':
                    p=p[:3]+[(-.45,10.7),(.25,10),(12.31,10),(13.73,12.63),scene['bats'][0]]
                if route['label']=='Pack negative to BAT−':
                    p=p[:3]+[(.72,11.5),(1.42,10.8),(11.75,10.8),(11.75,14.15),(12.77,15.17),scene['bats'][1]]
                if route['label']=='BAT+ to R1':
                    p=[scene['bats'][0],(11.15,12.63),(10.65,13.13),(10.65,15.5),(9,15.5)]
                if route['label']=='Sensing return to button GND':
                    p=[(7,15.48),(8.06,16.66)]+p[3:]
                if route['label']=='GND to GND':
                    # On paper stay in the gap between D6 and D5. The real
                    # jumper runs underneath, passing close to D5 in projection.
                    p[1:2]=[(15.73,3.3),(17,4.57),(17,7.85)]
                under = route['label'] in ('3V3 to B ON','GND to GND','D0 to C1 and R2')
                path(p, PAPER, .67)
                path(p, WIRE[route['net']], .4, under)
            for x,name,code in [(2,'C','SENSE'),(4,'ON','TAP'),
                                (6,'OFF','BLEED'),(8,'C','WAKE'),(10,'ON','VCC')]:
                rect((x-.95,3.58,1.9,1.65),PAPER,WIRE[code],.12,.14)
                text(x,4.72,name,.76,'middle',INK,700)
            rect((1.35,.1,9.1,2.22),'#d2dcdd',INK,.13,.2)
            text(3,1.7,'A',1.12,'middle',WIRE['SENSE'],700)
            text(8,1.7,'B',1.12,'middle',WIRE['VCC'],700)
            circle(13.73,12.63,.19,WIRE['POS'],.28)
            for (x, y), name in zip(scene['bats'], ['BAT+', 'BAT−']):
                rect((x-.87,y-.45,1.74,.9),'#f9e6b8',INK,.08,.12)
                text(x-2.9,y-.5,name,.91,'start',INK,700)
        # Example insulated support. The filled bars are shared pads.
        # Offset it 2 mm in the enlarged view to expose both pack leads.
        if large:
            group(0,2)
        rect((2,9.3,8,5),'#eff7f5',TEAL,.12,.2)
        for x,net in [(3,'BLEED'),(5,'SENSE'),(7,'SENSE'),(9,'TAP')]:
            path([(x,9.3),(x,11.8)],WIRE[net],.4)
        path([(5,10.1),(7,10.1)],TEAL,.47)
        path([(3,13.48),(7,13.48),(7.72,14.3)],WIRE['GND'],.44)
        for name,x in scene['sense'].items():
            path([(x,11.8),(x,13.48)],WIRE['GND' if x!=9 else 'POS'],.4)
            rect((x-.86,11.05,1.72,1.5),PAPER,INK,.10,.1)
            if large:
                text(x,12.1,name,.89,'middle',INK,700)
        path([(9,13.48),(10,13.48)],WIRE['POS'],.4)
        if large:
            add('</g>')
        for label,(x,y) in scene['service'].items():
            circle(x,y,.75,TEAL,.17)
            if large:
                text(x,y+.34,label[0],.97,'middle',TEAL,700)
        pin_row(True,large)
        pin_row(False,large)

    add('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 180 246" width="180mm" height="246mm" '
        'font-family="Helvetica Neue,Helvetica,Arial,sans-serif" role="img" aria-labelledby="drawing-title">')
    add('<title id="drawing-title">Keychain console. Enlarged rear wiring and actual-size dry fit templates</title>')
    text(1,5,'ESPKEYCHAIN     /     04   SWITCHED SENSING',3,'start',TEAL,700)
    text(1,14,'Rear wiring & fit check',7.1,'start',INK,700)
    text(179,6,'OLED face down   ·   USB-C right',3.4,'end',INK,700)
    text(179,13,'Print at 100% on Letter or A4. Disable fit to page.',3.1,'end',MID)
    path([(1,18),(179,18)],MID,.24)
    text(1,24,'3×  /  Wiring',3.6,'start',TEAL,700)
    text(179,24,'BAT± underneath. Leave EN unwired. Dashed jumpers pass under the XIAO.',3.1,'end',MID)
    group(9,33,3)
    assembly(True)
    add('</g>')

    def block(y, title, lines):
        text(120,y,title,3.62,'start',TEAL,700)
        for n,line in enumerate(lines):
            text(120,y+5.3*(n+1),line,3.06)

    block(34,'Shared OLED + GY-521',[
        'VCC → B common    ·    GND → GND',
        'SCL → D5    ·    GPIO23    ·    ≈7 mm',
        'SDA → D4    ·    GPIO22    ·    ≈7 mm',
        'Keep D6 clear of GND. Skip VBUS.'])
    block(63,'MSS-22D18G2  ·  DPDT',[])
    for x,col in [(120,['Pole','A','B']),(130,['Common','D0','D1 + VCC']),(150,['OFF','Open','R3']),(162,['ON','R1','3V3'])]:
        for i,name in enumerate(col):
            text(x,69.5+i*5,name,3,'start',INK,700 if i==0 else 400)
    text(120,85,'B OFF → R3 (1 kΩ) → GND.',3.06,'start',INK,700)
    text(120,90,'C = common. Lugs spread for clarity.',3.06)
    block(98,'Switched sensing  ·  ON only',[
        'BAT+ → R1 (200 kΩ) → A ON.',
        'A common → D0. D0 → R2 → GND.',
        'R2 = 200 kΩ. C1 = 100 nF across R2.',
        'Verify half pack voltage before D0.'])
    block(127,'New wiring  ·  D1 HIGH wakes',[
        'Remove the old A ON ground wire.',
        'D1 follows VCC. Key joins D8 to GND.',
        'Use USB only first. Slide ON to upload.'])
    block(151,'Charge in either position',[
        'Protected cell + / − → BAT+ / BAT−.',
        'Verify polarity, 4.2 V / 120 mA',
        'compatibility and peak current.',
        'Isolate USB and pack before rework.'])
    if wiring_only:
        # Export the wiring part of the same drawing at README width.
        out[0] = out[0].replace('0 0 180 246', '-4 18 188 163').replace(
            'width="180mm" height="246mm"', 'width="1128" height="978"')
        out[1] = '<title id="drawing-title">Rear wiring. USB-C on right, OLED face down</title>'
        out.insert(2, '<rect x="-4" y="18" width="188" height="163" fill="white"/>')
        add('</svg>')
        return ''.join(out)
    path([(1,179),(179,179)],MID,.25)
    text(1,186,'1×  /  Dry fit only',3.8,'start',TEAL,700)
    text(179,186,'Verify the 50 mm bar before placing parts. Do not drill from this sheet.',3.1,'end',MID)
    group(5,196)
    assembly()
    add('</g>')
    for pos,gyro,name in [(49,True,'GY-521 · chips down'),(88,False,'XIAO · shield up')]:
        x,y,w,h=scene['gyro' if gyro else 'xiao']
        text(pos,197,name,3,'start',INK,700)
        group(pos-x,200-y)
        rect((x,y,w,h))
        pin_row(gyro)
        if gyro:
            text(x+1.3,y+4.7,'VCC',1.7)
            for dx in [2.25,18.07]:
                circle(x+dx,y+13.2,1.55,MID)
        else:
            text(x+2,y+5.3,'D6',1.65)
            rect((30,9.42,5.77,8.96),'#eef2f1')
            text(32.86,14.4,'USB',1.9,'middle')
        add('</g>')
    text(49,225,'Match the first four holes without force.',3.05)
    text(49,230,'Check the post height and both gaps.',3.05)
    text(49,235,'If parts touch, use short insulated jumpers',3.05)
    text(49,240,'and raise or offset the sensor board.',3.05)
    text(125,197,'Scale check',3,'start',INK,700)
    path([(125,204),(175,204)],INK,.32)
    for i in range(11):
        x=125+5*i
        path([(x,204),(x,204-(3 if i%2==0 else 1.5))],INK,.26)
    text(150,210,'50 mm',3.1,'middle')
    text(125,220,'Measured gaps',3.1,'start',TEAL,700)
    for y,label in [(227,'Display to IMU'),(234,'IMU to XIAO'),(241,'Total thickness')]:
        text(125,y,label,3)
        path([(150,y+.3),(167,y+.3)],MID,.18)
        text(169,y,'mm',3)
    add('</svg>')
    return ''.join(out)
