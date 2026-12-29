"""Convert the local DFF/TXD/IFP bank to indexed 3D meshes, no view directions."""
from life import models, skinMesh, clips, frames, poses, np, textures, sd, st
import fast_simplification as simplify
from scipy.spatial import cKDTree

def build(name, out):
    _, uv, faces = skinMesh(name)
    points = poses.verts[:, :3]
    original = np.asarray(faces)[:, [1, 0, 3]]
    # Weld the TXD seams before decimation. Map the new surface back onto
    # the original skeleton so every animation shares the same topology.
    welded, indices = np.unique(points.round(5), axis=0, return_inverse=True)
    for budget in (216, 184, 150, 112):
        v, tri = simplify.simplify(welded, indices[original], target_count=budget)
        if len(v) < 256 and 4+6*len(v)+5*len(tri) <= 2048:
            break
    else:
        raise ValueError(name)
    assert 20 < len(tri) and 0 <= tri.min() <= tri.max() < len(v)
    dist, near = cKDTree(points).query(v, k=4)
    weights = 1/(dist**2+1e-8)
    weights /= weights.sum(axis=1, keepdims=True)
    uv = np.asarray(uv)[original].mean(axis=1)
    _, source = cKDTree(points[original].mean(axis=1)).query(v[tri].mean(axis=1))
    tex = np.asarray(next(iter(textures(name, 128).values())).convert('RGB'))
    x, y = (uv[source]*128).astype(int).T % 128
    r, g, b = tex[y, x].astype(np.uint16).T
    colors = ((r>>3)<<11) | ((g>>2)<<5) | (b>>3)
    head = st.pack('<HH', len(v), len(tri))
    tail = tri.astype('u1').tobytes()+colors.astype('<u2').tobytes()
    # Only skin the decimated vertices. Preserve all four bone influences.
    bind = np.column_stack((v, np.ones(len(v))))
    bones = poses.skin[near]
    blends = poses.w[near]*weights[...,None]
    poses.skin = bones.reshape(len(v),-1)
    poses.w = blends.reshape(len(v),-1)
    poses.verts = bind
    for tag, count in clips(name)+[('KO_skid_back',8)]:
        for xyz in frames(tag, count):
            out.write((head+xyz+tail).ljust(2048,b'\0'))

if __name__ == '__main__':
    target=sd/'ped3d.tmp'
    with target.open('wb') as out:
        out.write(st.pack('<4s3I',b'V3DP',len(models),72,2048).ljust(512,b'\0'))
        for i,name in enumerate(models):
            build(name, out)
            assert out.tell()==512+(i+1)*72*2048
            if not i%20: print(i,name,flush=True)
    target.replace(sd/'ped3d.bin')
