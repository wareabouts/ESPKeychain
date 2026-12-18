"""Print-space transforms, binary STL, and a generic 3MF plate, in millimeters."""
from io import BytesIO
import struct
from xml.etree import ElementTree as ET
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from solid import bounds, sub, unit, cross, inspect

# The assembly is left-handed (rear view, Y down). Convert to a
# right-handed build plane and reverse winding exactly once.
def on_plate(name,tris):
    def orient(p):
        x,y,z=p
        if name=='Front': return x,-y,z
        if name=='Button': return z,-y,-x
        return -x,-y,-z
    bb=bounds(orient(v) for t in tris for v in t)
    def vertex(v):
        return tuple(round(n-a,7) for n,(a,b) in zip(orient(v),bb))
    return [(vertex(a),vertex(c),vertex(b)) for a,b,c in tris]

def stl(name,faces):
    buffer=BytesIO()
    buffer.write(struct.pack('<80sI',f'ESPKeychain {name} / mm / pre-oriented for PLA'.encode(),len(faces)))
    for a,b,c in faces:
        normal=unit(cross(sub(b,a),sub(c,a)))
        buffer.write(struct.pack('<12fH',*normal,*a,*b,*c,0))
    return buffer.getvalue()

def read_stl(blob):
    size,=struct.unpack_from('<I',blob,80)
    assert len(blob)==84+50*size
    return [(v[3:6],v[6:9],v[9:12]) for v in struct.iter_unpack('<12fH',blob[84:])]

CORE='http://schemas.microsoft.com/3dmanufacturing/core/2015/02'
XML='http://www.w3.org/XML/1998/namespace'
TYPES=b'''<?xml version="1.0" encoding="UTF-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
 <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
 <Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>
</Types>'''
RELS=b'''<?xml version="1.0" encoding="UTF-8"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
 <Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>
</Relationships>'''
LAYOUT={'Front':(72,111),'Back':(133,111),'Divider':(105,81),'Button':(153,88)}

def manufacture(parts,layout):
    root=ET.Element('model',{'xmlns':CORE, 'unit':'millimeter', f'{{{XML}}}lang':'en-US'})
    ET.SubElement(root,'metadata',name='Title').text='ESPKeychain | Square case'
    resources=ET.SubElement(root,'resources')
    build=ET.SubElement(root,'build')
    for k,(name,faces) in enumerate(parts.items(),1):
        mesh=ET.SubElement(ET.SubElement(resources,'object',id=str(k),type='model',name=name),'mesh')
        vertices=ET.SubElement(mesh,'vertices')
        ids={}
        triangles=ET.SubElement(mesh,'triangles')
        for f in faces:
            for p in f:
                if p not in ids:
                    ids[p]=str(len(ids))
                    ET.SubElement(vertices,'vertex',**dict(zip('xyz',map(str,p))))
            ET.SubElement(triangles,'triangle',v1=ids[f[0]],v2=ids[f[1]],v3=ids[f[2]])
        x,y=layout[name]
        ET.SubElement(build,'item',objectid=str(k),transform=f'1 0 0 0 1 0 0 0 1 {x} {y} 0')
    buf=BytesIO()
    with ZipFile(buf,'w') as z:
        for file,body in [('[Content_Types].xml',TYPES),('_rels/.rels',RELS),
                          ('3D/3dmodel.model',ET.tostring(root,encoding='UTF-8',xml_declaration=True))]:
            z.writestr(ZipInfo(file),body,compress_type=ZIP_DEFLATED)
    return buf.getvalue()

def verify_3mf(data,parts):
    with ZipFile(BytesIO(data)) as z:
        assert z.testzip() is None
        root=ET.fromstring(z.read('3D/3dmodel.model'))
    assert root.tag==f'{{{CORE}}}model' and root.get('unit')=='millimeter'
    tag=lambda name:f'{{{CORE}}}{name}'
    objects={o.get('id'):o for o in root.find(tag('resources'))}
    placed=[]
    names=[]
    for item in root.find(tag('build')):
        obj=objects[item.get('objectid')]
        name=obj.get('name')
        names.append(name)
        mesh=obj.find(tag('mesh'))
        vs=[tuple(float(v.get(k)) for k in 'xyz') for v in mesh.find(tag('vertices'))]
        actual=[tuple(vs[int(t.get(k))] for k in ('v1','v2','v3')) for t in mesh.find(tag('triangles'))]
        assert actual==parts[name]
        m=list(map(float,item.get('transform').split()))
        assert m[:9]==[1,0,0,0,1,0,0,0,1] and m[11]==0
        box=[(a+d,b+d) for (a,b),d in zip(bounds(vs),m[9:])]
        assert box[2][0]==0 and all(0<=a<b<=256 for a,b in box)
        for other in placed:
            assert any(a>=v+5 or b+5<=u for (a,b),(u,v) in zip(box[:2],other[:2]))
        placed.append(box)
    assert sorted(names)==sorted(parts)
    print('3MF verified. All four print meshes match, lie on Z=0 and have at least 5 mm separation.')

def export(parts,directory):
    ready={name:on_plate(name,faces) for name,faces in parts.items()}
    files={}
    for name,faces in ready.items():
        blob=stl(name,faces)
        reloaded=read_stl(blob)
        inspect(name+'.stl',reloaded)
        files[name+'.stl']=blob
    plate=manufacture(ready,LAYOUT)
    verify_3mf(plate,ready)
    files['ESPKeychain.3mf']=plate
    directory.mkdir(exist_ok=True)
    for filename,blob in files.items():
        (directory/filename).write_bytes(blob)
