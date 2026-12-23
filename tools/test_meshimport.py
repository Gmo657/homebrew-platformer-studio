#!/usr/bin/env python3
"""Test automatique de l'import de personnages (OBJ, STL, PLY, GLB) et de la simplification."""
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
