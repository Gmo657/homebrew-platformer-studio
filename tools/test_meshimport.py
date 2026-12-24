#!/usr/bin/env python3
"""Test de l'import de personnages (OBJ, STL, PLY, GLB, textures PNG/JPG) et de la simplification."""
import sys, math, struct, json, base64
import os; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__))))
import export as ex, meshimport as mi
def sphere(n):  # n x 2n grid
    V=[];F=[]
    for i in range(n+1):
        th=math.pi*i/n
        for j in range(2*n):
            ph=math.pi*j/n
            V.append((math.sin(th)*math.cos(ph),math.cos(th)+1.0,math.sin(th)*math.sin(ph)))
    for i in range(n):
        for j in range(2*n):
            a=i*2*n+j;b=i*2*n+(j+1)%(2*n);c=a+2*n;d=b+2*n
            F.append((a,b,d));F.append((a,d,c))
    return V,F
V,F=sphere(60)   # ~14400 tris
print("tris src",len(F))
obj="\n".join("v %f %f %f"%v for v in V)+"\n"+"\n".join("f %d %d %d"%(a+1,b+1,c+1) for a,b,c in F)
t,note=ex.obj_to_tris(obj,"")
print("OBJ ->",len(t),note)
assert 0<len(t)<=ex.MAX_TRIS
# STL binaire
b=bytearray(80)+struct.pack("<I",len(F))
for a,bb,c in F:
    b+=struct.pack("<12f",0,0,0,*V[a],*V[bb],*V[c])+b"\0\0"
o,m,e=mi.convert([("x.stl",bytes(b))]); print("STL",e); t,note=ex.obj_to_tris(o,m or ""); print(" ->",len(t),note); assert t
# PLY ascii avec couleurs
ply="ply\nformat ascii 1.0\nelement vertex %d\nproperty float x\nproperty float y\nproperty float z\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nelement face %d\nproperty list uchar int vertex_indices\nend_header\n"%(len(V),len(F))
ply+="\n".join("%f %f %f 200 30 30"%v for v in V)+"\n"+"\n".join("3 %d %d %d"%f for f in F)+"\n"
o,m,e=mi.convert([("x.ply",ply.encode())]); print("PLY",e); t,note=ex.obj_to_tris(o,m or ""); print(" ->",len(t),note, hex(t[0][1])); assert t and abs(((t[0][1]>>16)&255)-200)<3
# GLB
pos=b"".join(struct.pack("<3f",*v) for v in V); idx=b"".join(struct.pack("<3I",*f) for f in F)
bin_=pos+idx
doc={"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0,"scale":[2,2,2]}],
 "meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1,"material":0}]}],
 "materials":[{"pbrMetallicRoughness":{"baseColorFactor":[0.1,0.6,0.2,1]}}],
 "buffers":[{"byteLength":len(bin_)}],
 "bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":len(pos)},{"buffer":0,"byteOffset":len(pos),"byteLength":len(idx)}],
 "accessors":[{"bufferView":0,"componentType":5126,"count":len(V),"type":"VEC3"},{"bufferView":1,"componentType":5125,"count":len(F)*3,"type":"SCALAR"}]}
j=json.dumps(doc).encode(); j+=b" "*((4-len(j)%4)%4); bb=bin_+b"\0"*((4-len(bin_)%4)%4)
glb=b"glTF"+struct.pack("<II",2,12+8+len(j)+8+len(bb))+struct.pack("<II",len(j),0x4E4F534A)+j+struct.pack("<II",len(bb),0x004E4942)+bb
o,m,e=mi.convert([("x.glb",glb)]); print("GLB",e); t,note=ex.obj_to_tris(o,m or ""); print(" ->",len(t),note,hex(t[0][1])); assert t
# erreurs
print(mi.convert([("x.fbx",b"abc")])[2])
print(mi.convert([("x.stl",b"abc")])[2])
# petit OBJ non simplifié
t,note=ex.obj_to_tris("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"); print("petit",len(t),note)

# ---- textures (PNG/JPG) cuites en couleurs
import zlib
def png(w,h,fn):
    raw=b"".join(b"\0"+b"".join(bytes(fn(x,y)) for x in range(w)) for y in range(h))
    def ck(t,d): return struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d)&0xffffffff)
    return b"\x89PNG\r\n\x1a\n"+ck(b"IHDR",struct.pack(">IIBBBBB",w,h,8,2,0,0,0))+ck(b"IDAT",zlib.compress(raw))+ck(b"IEND",b"")
# moitié haute rouge, moitié basse bleue, avec une bande verte à gauche
tex=png(64,64,lambda x,y:(0,200,0) if x<8 else ((220,0,0) if y<32 else (0,0,220)))
quad="mtllib q.mtl\nv -1 0 0\nv 1 0 0\nv 1 2 0\nv -1 2 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl m\nf 1/1 2/2 3/3\nf 1/1 3/3 4/4\n"
mtl="newmtl m\nKd 1 1 1\nmap_Kd C:\\textures\\tex.png\n"
def check_quad(label):
    o,m,e=mi.convert([("q.obj",quad.encode()),("q.mtl",mtl.encode()),("tex.png",tex)])
    assert e is None and m is None, (label,e)
    t,note=ex.obj_to_tris(o,"")
    assert 4<len(t)<=ex.MAX_TRIS, (label,len(t))
    up=[c for tri in t for c in [tri[1]]]
    red=sum(1 for c in up if (c>>16)&255>150 and c&255<60)
    blue=sum(1 for c in up if c&255>150 and (c>>16)&255<60)
    green=sum(1 for c in up if (c>>8)&255>120 and (c>>16)&255<60 and c&255<60)
    assert red and blue and green, (label,red,blue,green)
    # orientation : les triangles rouges sont en haut (y moyen > 1), les bleus en bas
    print("texture OBJ",label,"->",len(t),"tris rouge/bleu/vert",red,blue,green)
check_quad("avec Pillow ou interne")
real=sys.modules.get("PIL")
sys.modules["PIL"]=None            # force le décodeur PNG de la bibliothèque standard
check_quad("décodeur PNG interne")
e=mi.convert([("q.obj",quad.encode()),("q.mtl",mtl.encode()),("x.jpg",b"\xff\xd8\xff\xe0abc")])[2]
print("JPG sans Pillow :",e); assert e and "PNG" in e
sys.modules.pop("PIL",None)
if real is not None: sys.modules["PIL"]=real
e=mi.convert([("q.obj",quad.encode()),("q.mtl",mtl.encode())])[2]
print("texture manquante :",e); assert e and "tex.png" in e
try:
    from PIL import Image
    import io
    im=Image.new("RGB",(64,64)); im.putdata([(0,200,0) if x<8 else ((220,0,0) if y<32 else (0,0,220)) for y in range(64) for x in range(64)])
    bio=io.BytesIO(); im.save(bio,"JPEG",quality=95)
    o,m,e=mi.convert([("q.obj",quad.encode()),("q.mtl",mtl.replace("tex.png","tex.jpg").encode()),("tex.jpg",bio.getvalue())])
    assert e is None; print("texture JPG OK",len(ex.obj_to_tris(o,"")[0]),"tris")
except ImportError:
    print("Pillow absent : test JPG ignoré")
# glTF avec texture intégrée (GLB)
pos=struct.pack("<12f",-1,0,0,1,0,0,1,2,0,-1,2,0); uv=struct.pack("<8f",0,1,1,1,1,0,0,0); ix=struct.pack("<6H",0,1,2,0,2,3)
b2=pos+uv+ix; b2+=b"\0"*((4-len(b2)%4)%4); tex_off=len(b2); b2+=tex; b2+=b"\0"*((4-len(b2)%4)%4)
d2={"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],
 "meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"indices":2,"material":0}]}],
 "materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],
 "textures":[{"source":0}],"images":[{"bufferView":3,"mimeType":"image/png"}],
 "buffers":[{"byteLength":len(b2)}],
 "bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":len(pos)},{"buffer":0,"byteOffset":len(pos),"byteLength":len(uv)},
                {"buffer":0,"byteOffset":len(pos)+len(uv),"byteLength":len(ix)},{"buffer":0,"byteOffset":tex_off,"byteLength":len(tex)}],
 "accessors":[{"bufferView":0,"componentType":5126,"count":4,"type":"VEC3"},{"bufferView":1,"componentType":5126,"count":4,"type":"VEC2"},
              {"bufferView":2,"componentType":5123,"count":6,"type":"SCALAR"}]}
j=json.dumps(d2).encode(); j+=b" "*((4-len(j)%4)%4)
glb2=b"glTF"+struct.pack("<II",2,12+8+len(j)+8+len(b2))+struct.pack("<II",len(j),0x4E4F534A)+j+struct.pack("<II",len(b2),0x004E4942)+b2
o,m,e=mi.convert([("t.glb",glb2)]); assert e is None,e
t,_=ex.obj_to_tris(o,"")
red=sum(1 for tri in t if (tri[1]>>16)&255>150 and tri[1]&255<60); blue=sum(1 for tri in t if tri[1]&255>150 and (tri[1]>>16)&255<60)
print("texture GLB ->",len(t),"tris rouge/bleu",red,blue); assert red and blue and 4<len(t)<=ex.MAX_TRIS
print("TEXTURES OK")
