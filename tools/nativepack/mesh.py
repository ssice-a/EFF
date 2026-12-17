"""Encode author arrays into the current Endfield Mesh TypeTree layout."""
from __future__ import annotations
import copy
import numpy as np
from .type_tree import RawArray, require


def vector(values):
    return dict(zip(('x', 'y', 'z'), (float(v) for v in values)))


def aabb(positions):
    low, high = positions.min(axis=0), positions.max(axis=0)
    return dict(m_Center=vector((low+high)*.5), m_Extent=vector((high-low)*.5))


def unit(values, label):
    lengths = np.linalg.norm(values, axis=1)
    require(np.all(np.isfinite(lengths)) and np.all(lengths > 1e-10), 'degenerate '+label)
    return values / lengths[:, None]


def unpack_frames(words):
    def signed(shift):
        bits = ((words >> shift) & 1023).astype(np.int32)
        return np.where(bits >= 512, bits-1024, bits) / 511.
    x, y, angle = signed(0), signed(10), signed(20)
    z = 1-np.abs(x)-np.abs(y)
    old_x = x.copy()
    x = np.where(z < 0, (1-np.abs(y))*np.where(x >= 0, 1., -1.), x)
    y = np.where(z < 0, (1-np.abs(old_x))*np.where(y >= 0, 1., -1.), y)
    normal = unit(np.column_stack((x,y,z)), 'decoded normal')
    seed = np.column_stack((normal[:,1]-normal[:,2], normal[:,2]-normal[:,0], normal[:,0]-normal[:,1]))
    basis = unit(seed-np.sum(seed*normal, axis=1)[:,None]*normal, 'frame basis')
    bitangent = unit(np.cross(normal,basis), 'bitangent basis')
    dx = 1-2*np.abs(angle)
    dy = (1-np.abs(dx))*np.where(angle < 0, -1., 1.)
    tangent = unit(dx[:,None]*basis+dy[:,None]*bitangent, 'decoded tangent')
    handed = np.where(words >> 31, 1., -1.)
    return normal, np.column_stack((tangent,handed))


def expand_shaped_frames(mesh):
    """Give native CPU shape/skin jobs Float32 normal and tangent channels."""
    if not mesh['m_Shapes']['channels'].items():
        return False
    vertex = mesh['m_VertexData']
    count = vertex['m_VertexCount'].data
    channels = vertex['m_Channels'].items()
    require(0 < count <= 4000000 and len(channels) == 14, 'shaped vertex count/channels')
    descriptors = [{k: c[k].data for k in ('stream', 'offset', 'format', 'dimension')} for c in channels]
    widths = (4, 2, 1, 1, 2, 2, 1, 1, 2, 2, 4, 4)
    strides, starts = [0]*4, [0]*4
    occupied = [set() for _ in range(4)]
    for c in descriptors:
        dim = c['dimension'] & 15
        if not dim:
            continue
        s, off, fmt = c['stream'], c['offset'], c['format']
        require(0 < dim <= 4 and 0 <= s < 4 and 0 <= fmt < 12 and 0 <= off and off+dim*widths[fmt] <= 256,
                'shaped vertex channel extent')
        extent = set(range(off, off+dim*widths[fmt]))
        require(not occupied[s] & extent, 'shaped vertex overlapping channels')
        occupied[s] |= extent
        strides[s] = max(strides[s], off+dim*widths[fmt])
    size = 0
    for s in range(4):
        starts[s] = size
        size = (size+count*strides[s]+15) & ~15
    old = vertex['m_DataSize'].data
    require(len(old) == size, 'shaped vertex byte extent')
    require(descriptors[0] == dict(stream=0, offset=0, format=0, dimension=3), 'shaped position contract')
    if (descriptors[1] == dict(stream=0, offset=12, format=0, dimension=3) and
        descriptors[2] == dict(stream=0, offset=24, format=0, dimension=4) and strides[0] == 40):
        return False
    require(descriptors[1] == dict(stream=0, offset=12, format=0, dimension=0x31) and
            not descriptors[2]['dimension'] & 15 and strides[0] == 16, 'unsupported shaped frame storage')
    words = np.ndarray((count,), dtype='<u4', buffer=old, offset=12, strides=(16,)).copy()
    require(np.all(words & 0x40000000), 'shaped packed frame marker missing')
    normal, tangent = unpack_frames(words)
    stream = np.empty((count, 10), dtype='<f4')
    stream[:, :3] = np.ndarray((count, 3), dtype='<f4', buffer=old, strides=(16, 4))
    stream[:, 3:6], stream[:, 6:10] = normal, tangent
    data = bytearray(stream.tobytes())
    data.extend(bytes((-len(data)) % 16))
    for s in range(1, 4):
        data.extend(old[starts[s]:starts[s]+count*strides[s]])
        data.extend(bytes((-len(data)) % 16))
    channels[1].set('dimension', 3)
    for name, value in dict(stream=0, offset=24, format=0, dimension=4).items():
        channels[2].set(name, value)
    vertex.set('m_DataSize', bytes(data))
    return True


def pack_frames(normals, tangents):
    normals = unit(normals, 'author normal')
    octa = normals / np.sum(np.abs(normals), axis=1)[:,None]
    x, y = octa[:,0].copy(), octa[:,1].copy()
    x = np.where(octa[:,2]<0, (1-np.abs(octa[:,1]))*np.where(octa[:,0]>=0,1.,-1.), x)
    y = np.where(octa[:,2]<0, (1-np.abs(octa[:,0]))*np.where(octa[:,1]>=0,1.,-1.), y)
    qx, qy = np.rint(x*511).astype(np.int32), np.rint(y*511).astype(np.int32)
    words = ((qx & 1023) | ((qy & 1023)<<10)).astype(np.uint32) | np.uint32(0x40000000)
    quantized_normals, _ = unpack_frames(words)
    seed = np.column_stack((quantized_normals[:,1]-quantized_normals[:,2], quantized_normals[:,2]-quantized_normals[:,0], quantized_normals[:,0]-quantized_normals[:,1]))
    basis = unit(seed-np.sum(seed*quantized_normals,axis=1)[:,None]*quantized_normals, 'quantized basis')
    bitangent = unit(np.cross(quantized_normals,basis), 'quantized bitangent')
    target = unit(tangents[:,:3]-np.sum(tangents[:,:3]*quantized_normals,axis=1)[:,None]*quantized_normals, 'author tangent')
    dx, dy = np.sum(target*basis,axis=1), np.sum(target*bitangent,axis=1)
    dx /= np.abs(dx)+np.abs(dy)
    angle = (1-dx)*.5*np.where(dy<0,-1.,1.)
    qa = np.rint(angle*511).astype(np.int32)
    require(np.all(np.isclose(np.abs(tangents[:,3]),1,atol=1e-6)), 'invalid tangent handedness')
    words |= ((qa & 1023).astype(np.uint32)<<20) | ((tangents[:,3]>0).astype(np.uint32)<<31)
    decoded_n, decoded_t = unpack_frames(words)
    normal_error = float(np.max(np.abs(decoded_n-normals)))
    tangent_error = float(np.max(np.abs(decoded_t[:,:3]-unit(tangents[:,:3],'author tangent'))))
    require(normal_error <= .006 and tangent_error <= .015, f'packed-frame precision exceeded: normal={normal_error}, tangent={tangent_error}')
    return words.astype('<u4'), dict(normalMaxError=normal_error,tangentMaxError=tangent_error)


def skin_stream(author):
    """Encode skinning only when the author has an actual bone palette."""
    count = author['vertex_count']
    palette = len(author['bone_paths'])
    require(len(author['bindposes']) == len(author['bone_hashes']) == palette,
            'author bone palette metadata differs')
    if not palette:
        require(not author['skin'], 'unskinned geometry contains skin influences')
        return b'', np.empty((0, 4)), np.empty((0, 4), dtype=np.uint32), 0.
    require(len(author['skin']) == count, 'author skin vertex count')
    weights = np.asarray([w for w, _ in author['skin']], dtype=np.float64)
    indices = np.asarray([b for _, b in author['skin']], dtype=np.uint32)
    require(weights.shape == indices.shape == (count, 4) and
            np.all(np.isfinite(weights)) and np.all(weights >= 0) and
            np.all(weights.sum(axis=1) > 0), 'invalid author skin influences')
    require(indices.max() < palette and indices.max() < 256, 'skin indices exceed palette or UInt8 storage')
    weights = weights / weights.sum(axis=1)[:, None]
    scaled = weights * 65535
    quantized = np.floor(scaled).astype(np.uint32)
    remainder = 65535 - quantized.sum(axis=1)
    order = np.argsort(-(scaled - quantized), axis=1, kind='stable')
    for extra in range(4):
        rows = np.where(remainder > extra)[0]
        quantized[rows, order[rows, extra]] += 1
    require(np.all(quantized.sum(axis=1) == 65535), 'UNorm16 weight sum')
    skin = np.empty(count, dtype=[('weights', '<u2', (4,)), ('bones', 'u1', (4,))])
    skin['weights'], skin['bones'] = quantized, indices
    error = float(np.max(np.abs(quantized / 65535 - np.asarray([w for w, _ in author['skin']]))))
    require(error <= 3e-5, 'skin quantization error')
    return skin.tobytes(), weights, indices, error


def frame_stream(source_channels, positions, normals, tangents):
    """Retain the source's packed or Float32 normal/tangent representation."""
    require(len(source_channels) == 14, 'unsupported source frame layout')
    if not tangents.size:
        require(np.all(np.isfinite(normals)), 'nonfinite author normal')
        stream = np.column_stack((positions, normals)).astype('<f4')
        return stream, 3, dict(normalMaxError=float(np.max(np.abs(stream[:,3:6]-normals))), tangentMaxError=0.)
    normal, tangent = source_channels[1], source_channels[2]
    dimension = normal['dimension'].data
    require(normal['format'].data == 0 and
            ((dimension == 0x31 and tangent['dimension'].data == 0) or
             (dimension == 3 and tangent['dimension'].data == 4 and tangent['format'].data == 0)),
            'unsupported source frame layout')
    if dimension == 0x31:
        frames, precision = pack_frames(normals, tangents)
        stream = np.empty((len(positions),4), dtype='<f4')
        stream[:,:3] = positions
        stream[:,3].view('<u4')[:] = frames
        return stream, dimension, precision
    require(np.all(np.isfinite(normals)) and np.all(np.isfinite(tangents)), 'nonfinite author frame')
    # Float storage can retain zero tangents, including loose vertices for
    # which Blender cannot construct a UV tangent. No packed-frame basis is
    # required or invented for this representation.
    stream = np.column_stack((positions, normals, tangents)).astype('<f4')
    return stream, dimension, dict(normalMaxError=float(np.max(np.abs(stream[:,3:6]-normals))),
                                   tangentMaxError=float(np.max(np.abs(stream[:,6:10]-tangents))))


def game_texture_coordinates(uv_channels, tangents, count, *, coordinate='unity-y-up-left-handed'):
    """Encode author UV/tangent values using the native Mesh coordinate convention."""
    require(count > 0 and len(uv_channels) == 8, 'UV channel count')
    blender_coordinates = coordinate == 'Blender'
    converted = []
    for channel, values in enumerate(uv_channels):
        if not values:
            converted.append(None)
            continue
        dimension = len(values) // count
        require(2 <= dimension <= 4 and len(values) == count * dimension, 'UV shape')
        uv = np.asarray(values, dtype='<f4').reshape(count, dimension)
        if blender_coordinates:
            uv = uv.copy()
            uv[:, 1] = 1.0 - uv[:, 1]
        converted.append(uv)
    tangent_values = np.asarray(tangents, dtype=np.float64).reshape(count, 4 if tangents else 0)
    if blender_coordinates and uv_channels[0] and tangent_values.size:
        tangent_values = tangent_values.copy()
        tangent_values[:, 3] *= -1.0
    return converted, tangent_values


def native_mesh(template, author, name):
    mesh = copy.deepcopy(template)
    count = author['vertex_count']
    positions = np.asarray(author['vertices'],dtype=np.float64).reshape(count,3)
    require(count>0 and np.all(np.isfinite(positions)), 'empty or nonfinite author geometry')
    normals = np.asarray(author['normals'],dtype=np.float64).reshape(count,3)
    uvs, tangents = game_texture_coordinates(
        author['uvs'], author['tangents'], count,
        coordinate=author.get('coordinate', 'unity-y-up-left-handed'))
    require(not author['additional'], 'additional native shape-normal payload is unsupported by the source schema')
    require(not mesh['m_CollisionMeshBaked'].data and not mesh['m_CollisionMeshOnly'].data, 'collision-only source Mesh unsupported')
    source_channels = mesh['m_VertexData']['m_Channels'].items()
    if author['blend_channels'] and not tangents.size:
        # The game's CPU morph path requires a complete Float32 frame even
        # for an untextured Mesh with no UV0 to derive tangents from.
        require(uvs[0] is None, 'shaped Mesh with UV0 requires author tangents')
        axes = np.eye(3)[np.argmin(np.abs(normals), axis=1)]
        tangent = unit(np.cross(axes, normals), 'shaped normal')
        tangents = np.column_stack((tangent, np.ones(count)))
        stream0 = np.column_stack((positions, normals, tangents)).astype('<f4')
        frame_dimension = 3
        precision = dict(normalMaxError=float(np.max(np.abs(stream0[:, 3:6] - normals))),
                         tangentMaxError=float(np.max(np.abs(stream0[:, 6:10] - tangents))))
    else:
        stream0, frame_dimension, precision = frame_stream(source_channels, positions, normals, tangents)
    channels = [dict(stream=0,offset=0,format=0,dimension=0) for _ in range(14)]
    channels[0] = dict(stream=0,offset=0,format=0,dimension=3)
    channels[1] = dict(stream=0,offset=12,format=0,dimension=frame_dimension)
    if frame_dimension == 3 and tangents.size:
        channels[2] = dict(stream=0,offset=24,format=0,dimension=4)
    arrays = []
    offset = 0
    for i,values in enumerate(uvs):
        if values is None: continue
        dim = values.shape[1]
        flags = source_channels[i+4]['dimension'].data & 0xf0
        channels[i+4] = dict(stream=1,offset=offset,format=0,dimension=flags|dim)
        arrays.append(values)
        offset += dim*4
    if author['colors']:
        channels[3]=dict(stream=1,offset=offset,format=0,dimension=4)
        arrays.append(np.asarray(author['colors'],dtype='<f4').reshape(count,4))
        offset+=16
    require(offset<=255, 'vertex stream stride exceeds byte offset')
    stream1 = np.column_stack(arrays).astype('<f4').tobytes() if arrays else b''
    skin, weights, indices, weight_error = skin_stream(author)
    if skin:
        channels[12]=dict(stream=2,offset=0,format=4,dimension=4)
        channels[13]=dict(stream=2,offset=8,format=6,dimension=4)
    vertex_data=bytearray()
    for stream in (stream0.tobytes(),stream1,skin):
        vertex_data.extend(stream)
        vertex_data.extend(bytes((-len(vertex_data))%16))
    mesh.set('m_Name',name)
    write_shapes(mesh,author)
    low_positions, high_positions = shape_envelope(author)
    local_bounds=aabb(np.vstack((low_positions,high_positions)))
    width=4 if max(author['indices'])>65535 else 2
    submeshes=[]
    covered=[]
    for topology,start,length,base,first,vertices in author['submeshes']:
        require(topology==0 and start>=0 and length>=0 and length%3==0 and
                start+length<=len(author['indices']), 'invalid author SubMesh index range/topology')
        covered.extend(range(start,start+length))
        sub=copy.deepcopy(mesh['m_SubMeshes'].items()[0])
        for key,value in dict(firstByte=start*width,indexCount=length,topology=topology,baseVertex=base,
                              firstVertex=first,vertexCount=vertices,localAABB=local_bounds).items():
            sub.set(key,value)
        submeshes.append(sub)
    require(covered==list(range(len(author['indices']))), 'author SubMeshes do not cover indices in order')
    mesh['m_SubMeshes'].set_items(submeshes)
    mesh.set('m_IndexFormat',1 if width==4 else 0)
    mesh['m_IndexBuffer'].set_items(np.asarray(author['indices'],dtype='<u4' if width==4 else '<u2').tobytes())
    matrix_schema=mesh['m_BindPose'].array_node().schema.children[1]
    matrix_fields={c.name for c in matrix_schema.children}
    require(matrix_fields=={f'e{r}{c}' for r in range(4) for c in range(4)}, 'native bindpose schema')
    mesh['m_BindPose'].set_items([{f'e{r}{c}':v[r+c*4] for r in range(4) for c in range(4)} for v in author['bindposes']])
    mesh['m_BoneNameHashes'].set_items(author['bone_hashes'])
    per_bone=[]
    for slot,values in enumerate(author['bindposes']):
        selected=np.any((indices==slot)&(weights>0),axis=1)
        if np.any(selected):
            matrix=np.asarray(values).reshape(4,4,order='F')
            low,high=transformed_envelope(low_positions[selected],high_positions[selected],matrix)
        else:
            low=high=np.zeros(3)
        per_bone.append(dict(m_Min=vector(low),m_Max=vector(high)))
    mesh['m_BonesAABB'].set_items(per_bone)
    mesh['m_VariableBoneCountWeights']['m_Data'].set_items([])
    mesh.set('m_MeshCompression',0)
    mesh['m_VertexData'].set('m_VertexCount',count)
    mesh['m_VertexData']['m_Channels'].set_items(channels)
    mesh['m_VertexData'].set('m_DataSize',bytes(vertex_data))
    expand_shaped_frames(mesh)
    for packed in mesh['m_CompressedMesh'].data.values():
        if isinstance(packed.data,dict):
            packed.set('m_NumItems',0)
            packed['m_Data'].set_items(b'')
            packed.set('m_BitSize',0)
            for key in ('m_Range','m_Start'):
                if key in packed.data: packed.set(key,0.)
    mesh['m_CompressedMesh'].set('m_UVInfo',0)
    mesh.set('m_LocalAABB',local_bounds)
    for key in ('m_BakedConvexCollisionMesh','m_BakedTriangleCollisionMesh'):
        require(not mesh[key].items(), 'nonempty native collision payload requires its own rebuild')
    mesh['m_StreamData'].set('offset',0)
    mesh['m_StreamData'].set('size',0)
    mesh['m_StreamData'].set('path','')
    mesh.set('m_BonesPerVertex',4 if skin else 0)
    if not skin:
        mesh.set('m_RootBoneNameHash',0)
    precision.update(weightMaxError=weight_error,indexBytes=width)
    return mesh,precision


def _pack_blend_vertices_raw(element_schema, vertices, vertex_count):
    """Fast vectorized packer for Unity BlendShapeVertex arrays, matching the
    exact field order declared by `element_schema` (40 bytes/record)."""
    names = [c.name for c in element_schema.children]
    if set(names) != {'vertex', 'normal', 'tangent', 'index'} or element_schema.align:
        return None
    dtype_fields = []
    for c in element_schema.children:
        if c.name == 'index':
            if c.type not in ('unsigned int', 'UInt32') or c.align:
                return None
            dtype_fields.append(('index', '<u4'))
        else:
            if ([sc.name for sc in c.children] != ['x', 'y', 'z']
                    or any(sc.type != 'float' or sc.align for sc in c.children)
                    or c.align):
                return None
            dtype_fields.append((c.name, '<3f4'))
    n = len(vertices)
    if n == 0:
        return RawArray(0, b'')
    require(0 <= vertex_count <= 0xFFFFFFFF, 'shape vertex count out of u32 range')
    arr = np.empty(n, dtype=np.dtype(dtype_fields))
    idx = np.fromiter((v[0] for v in vertices), dtype=np.int64, count=n)
    require(bool(np.all((idx >= 0) & (idx < vertex_count))), 'shape vertex range/finite')
    pos = np.asarray([v[1] for v in vertices], dtype='<f4')
    nrm = np.asarray([v[2] for v in vertices], dtype='<f4')
    tan = np.asarray([v[3] for v in vertices], dtype='<f4')
    require(pos.shape == (n, 3) and nrm.shape == (n, 3) and tan.shape == (n, 3)
            and bool(np.all(np.isfinite(pos)) and np.all(np.isfinite(nrm)) and np.all(np.isfinite(tan))),
            'shape vertex range/finite')
    arr['index'] = idx.astype('<u4')
    arr['vertex'] = pos
    arr['normal'] = nrm
    arr['tangent'] = tan
    return RawArray(n, arr.tobytes())


def write_shapes(mesh, author):
    shapes = mesh['m_Shapes']
    require(set(shapes.data)=={'vertices','shapes','channels','fullWeights'}, 'native shape schema')
    vertices = author['blend_vertices']
    require(len(author['blend_frames']) == len(author['blend_weights']), 'shape frame weight count')
    require(all(not frame[5] for frame in author['blend_frames']), 'additional shape normals unsupported')
    frames = []
    for name, first, count, has_normals, has_tangents, _ in author['blend_frames']:
        require(first+count<=len(vertices), 'shape frame vertex range')
        frames.append(dict(firstVertex=first,vertexCount=count,hasNormals=has_normals,hasTangents=has_tangents))
    channels=[]
    covered=[]
    for name, hash_value, first, count in author['blend_channels']:
        require(count>0 and first+count<=len(frames), 'shape channel frame range')
        require(all(author['blend_frames'][i][0]==name for i in range(first,first+count)), 'shape frame channel identity')
        channels.append(dict(name=name,nameHash=hash_value,frameIndex=first,frameCount=count))
        covered.extend(range(first,first+count))
    require(sorted(covered)==list(range(len(frames))), 'shape frames are not uniquely covered')
    raw_verts = None
    if hasattr(shapes['vertices'], 'array_node'):
        elem_schema = shapes['vertices'].array_node().schema.children[1]
        raw_verts = _pack_blend_vertices_raw(elem_schema, vertices, author['vertex_count'])
    if raw_verts is not None:
        shapes['vertices'].set_items(raw_verts)
    else:
        require(all(0 <= v[0] < author['vertex_count'] and np.all(np.isfinite(np.asarray(v[1:]))) for v in vertices),
                'shape vertex range/finite')
        shapes['vertices'].set_items([dict(index=index,vertex=vector(position),normal=vector(normal),tangent=vector(tangent))
                                      for index,position,normal,tangent in vertices])
    shapes['shapes'].set_items(frames)
    shapes['channels'].set_items(channels)
    shapes['fullWeights'].set_items(author['blend_weights'])


def shape_envelope(author):
    """Conservative base + channel envelopes for simultaneous weights in [0,100]."""
    base=np.asarray(author['vertices'],dtype=np.float64).reshape(-1,3)
    lower,upper=base.copy(),base.copy()
    if not author['blend_channels']:
        return lower,upper
    all_bv = author['blend_vertices']
    bv_len = len(all_bv)
    vert_count = len(base)
    for name,_,first,count in author['blend_channels']:
        if count == 1:
            _,start,length,*_=author['blend_frames'][first]
            weight=author['blend_weights'][first]
            require(weight>0, 'shape envelope requires positive frame weights')
            if not length:
                continue
            require(start>=0 and length>=0 and start+length<=bv_len, 'shape frame vertex range')
            records=all_bv[start:start+length]
            ids=np.fromiter((v[0] for v in records), dtype=np.int64, count=length)
            require(bool(np.all((ids>=0)&(ids<vert_count))), 'shape frame vertex index range')
            require(len(np.unique(ids))==length,'duplicate shape frame vertex')
            deltas=np.asarray([v[1] for v in records], dtype=np.float64)*(100./weight)
            lower[ids]+=np.minimum(deltas, 0.0)
            upper[ids]+=np.maximum(deltas, 0.0)
            continue
        channel_low=np.zeros_like(base);channel_high=np.zeros_like(base)
        for frame_index in range(first,first+count):
            _,start,length,*_=author['blend_frames'][frame_index]
            weight=author['blend_weights'][frame_index]
            require(weight>0, 'shape envelope requires positive frame weights')
            if not length:
                continue
            require(start>=0 and length>=0 and start+length<=bv_len, 'shape frame vertex range')
            records=all_bv[start:start+length]
            ids=np.fromiter((v[0] for v in records), dtype=np.int64, count=length)
            require(bool(np.all((ids>=0)&(ids<vert_count))), 'shape frame vertex index range')
            require(len(np.unique(ids))==length,'duplicate shape frame vertex')
            deltas=np.asarray([v[1] for v in records], dtype=np.float64)*(100./weight)
            channel_low[ids]=np.minimum(channel_low[ids],deltas)
            channel_high[ids]=np.maximum(channel_high[ids],deltas)
        lower+=channel_low;upper+=channel_high
    return lower,upper


def transformed_envelope(lower,upper,matrix):
    center=(lower+upper)*.5;extent=(upper-lower)*.5
    transformed=center@matrix[:3,:3].T+matrix[:3,3]
    radius=extent@np.abs(matrix[:3,:3]).T
    return (transformed-radius).min(0),(transformed+radius).max(0)


def renderer_bounds(author,root_bind):
    lower,upper=shape_envelope(author)
    low,high=transformed_envelope(lower,upper,root_bind)
    return dict(m_Center=vector((low+high)*.5),m_Extent=vector((high-low)*.5))


def decode_native_mesh(mesh, bone_paths):
    """Decode a native Mesh TypeTree into the portable EFFMESH author arrays."""
    vertex = mesh['m_VertexData']
    count = vertex['m_VertexCount'].data
    channels = vertex['m_Channels'].items()
    require(0 < count <= 4000000 and len(channels) == 14,
            'native Mesh vertex count/channel layout is unsupported')
    widths = (4, 2, 1, 1, 2, 2, 1, 1, 2, 2, 4, 4)
    dtypes = ('<f4', '<f2', 'u1', 'i1', '<u2', '<i2', 'u1', 'i1',
              '<u2', '<i2', '<u4', '<i4')
    descriptors = [{key: channel[key].data for key in
                    ('stream', 'offset', 'format', 'dimension')}
                   for channel in channels]
    strides, starts = [0]*4, [0]*4
    for descriptor in descriptors:
        dimension = descriptor['dimension'] & 15
        if not dimension:
            continue
        stream, offset, fmt = (descriptor['stream'], descriptor['offset'],
                              descriptor['format'])
        require(0 <= stream < 4 and 0 <= fmt < len(widths) and
                0 < dimension <= 4 and offset >= 0 and
                offset + dimension * widths[fmt] <= 256,
                'native Mesh channel extent is unsupported')
        strides[stream] = max(strides[stream], offset + dimension * widths[fmt])
    data = vertex['m_DataSize'].data
    size = 0
    for stream in range(4):
        starts[stream] = size
        size = (size + count * strides[stream] + 15) & ~15
    require(len(data) == size, 'native Mesh vertex stream extent differs')

    import numpy as np

    def channel(index, *, normalized=False):
        descriptor = descriptors[index]
        dimension = descriptor['dimension'] & 15
        if dimension == 0:
            return None
        stream, offset, fmt = (descriptor['stream'], descriptor['offset'],
                               descriptor['format'])
        values = np.ndarray((count, dimension), dtype=dtypes[fmt], buffer=data,
                            offset=starts[stream] + offset,
                            strides=(strides[stream], widths[fmt])).astype(np.float64)
        if normalized and fmt == 2:
            values /= 255.0
        elif normalized and fmt == 3:
            values = np.maximum(values / 127.0, -1.0)
        elif normalized and fmt == 4:
            values /= 65535.0
        elif normalized and fmt == 5:
            values = np.maximum(values / 32767.0, -1.0)
        return values

    positions = channel(0)
    require(descriptors[0]['format'] == 0 and descriptors[0]['dimension'] == 3,
            'native Mesh positions are not Float32x3')
    require(np.all(np.isfinite(positions)), 'native Mesh positions are nonfinite')

    normal_descriptor = descriptors[1]
    if normal_descriptor['dimension'] == 0x31:
        require(normal_descriptor['format'] == 0 and
                descriptors[2]['dimension'] == 0,
                'native packed Mesh frame layout differs')
        words = np.ndarray((count,), dtype='<u4', buffer=data,
                           offset=starts[normal_descriptor['stream']] +
                           normal_descriptor['offset'],
                           strides=(strides[normal_descriptor['stream']],)).copy()
        require(np.all(words & 0x40000000),
                'native packed Mesh frame marker is absent')
        normals, tangents = unpack_frames(words)
    else:
        require(normal_descriptor['format'] == 0 and
                normal_descriptor['dimension'] == 3 and
                descriptors[2]['format'] == 0 and
                descriptors[2]['dimension'] in (0, 4),
                'native Mesh Float32 frame layout differs')
        normals, tangents = channel(1), channel(2)
        if tangents is None:tangents = np.empty((count, 0))
    require(np.all(np.isfinite(normals)) and np.all(np.isfinite(tangents)),
            'native Mesh frame data is nonfinite')

    uvs = []
    for index in range(4, 12):
        values = channel(index)
        if values is not None:
            require(descriptors[index]['format'] == 0 and values.shape[1] >= 2,
                    'native Mesh UV channel is not Float32')
            values[:, 1] = 1.0 - values[:, 1]
            uvs.append(values.reshape(-1).tolist())
        else:
            uvs.append([])
    if uvs[0]:
        tangents[:, 3] *= -1.0

    colors = channel(3)
    if colors is not None:
        require(descriptors[3]['format'] == 0 and colors.shape[1] == 4,
                'native Mesh colors are not Float32x4')
    indices_data = bytes(mesh['m_IndexBuffer'].items())
    index_format = mesh['m_IndexFormat'].data
    require(index_format in (0, 1), 'native Mesh index format is unsupported')
    index_dtype = '<u2' if index_format == 0 else '<u4'
    indices = np.frombuffer(indices_data, dtype=index_dtype).astype(np.uint32)
    require(len(indices) > 0 and len(indices) % 3 == 0 and
            np.all(indices < count), 'native Mesh triangle indices are invalid')

    palette = len(bone_paths)
    bindposes = []
    for matrix in mesh['m_BindPose'].items():
        value = matrix.plain()
        bindposes.append([value[f'e{row}{column}']
                          for column in range(4) for row in range(4)])
    bone_hashes = [value.data for value in mesh['m_BoneNameHashes'].items()]
    require(len(bindposes) == len(bone_hashes) == palette,
            'native Mesh bone palette metadata differs')
    weights = channel(12, normalized=True)
    bone_indices = channel(13)
    if palette:
        require(weights is not None and bone_indices is not None and
                weights.shape == bone_indices.shape == (count, 4),
                'native Mesh skin channels are unsupported')
        require(descriptors[12]['format'] in (0, 1, 2, 3, 4, 5) and
                descriptors[13]['format'] in (0, 1, 2, 3, 6, 7, 8, 9, 10, 11),
                'native Mesh skin encoding is unsupported')
        require(np.all(np.isfinite(weights)) and np.all(weights >= 0) and
                np.all(bone_indices >= 0) and np.all(bone_indices < palette),
                'native Mesh skin values are invalid')
        sums = weights.sum(axis=1)
        require(np.all(sums > 0), 'native Mesh vertex has no skin influence')
        weights /= sums[:, None]
        skin = [(w.tolist(), b.astype(np.uint32).tolist())
                for w, b in zip(weights, bone_indices)]
    else:
        require(weights is None and bone_indices is None,
                'native unskinned Mesh contains skin channels')
        skin = []

    submeshes = []
    index_width = 2 if index_format == 0 else 4
    for row in mesh['m_SubMeshes'].items():
        native = row.plain()
        first_byte = native['firstByte']
        require(first_byte % index_width == 0,
                'native Mesh SubMesh byte offset is misaligned')
        submeshes.append((native['topology'], first_byte // index_width,
                          native['indexCount'], native['baseVertex'],
                          native['firstVertex'], native['vertexCount']))
    require(submeshes and all(row[0] == 0 and row[2] % 3 == 0
                              for row in submeshes),
            'native Mesh contains unsupported non-triangle SubMeshes')

    shape_data = mesh['m_Shapes']
    blend_vertices = []
    for row in shape_data['vertices'].items():
        value = row.plain()
        blend_vertices.append((value['index'],
                               [value['vertex'][axis] for axis in ('x', 'y', 'z')],
                               [value['normal'][axis] for axis in ('x', 'y', 'z')],
                               [value['tangent'][axis] for axis in ('x', 'y', 'z')]))
    blend_frames = []
    for row in shape_data['shapes'].items():
        value = row.plain()
        blend_frames.append(("", value['firstVertex'], value['vertexCount'],
                             value['hasNormals'], value['hasTangents'], False))
    blend_channels = []
    for row in shape_data['channels'].items():
        value = row.plain()
        first = value['frameIndex']
        stop = first + value['frameCount']
        require(value['frameCount'] > 0 and stop <= len(blend_frames),
                'native Mesh BlendShape channel range differs')
        for index in range(first, stop):
            frame = blend_frames[index]
            blend_frames[index] = (value['name'], *frame[1:])
        blend_channels.append((value['name'], value['nameHash'], first,
                               value['frameCount']))
    blend_weights = [value.data for value in shape_data['fullWeights'].items()]
    require(len(blend_frames) == len(blend_weights),
            'native Mesh BlendShape frame weights differ')
    additional_shape_normals = any(frame[5] for frame in blend_frames)
    require(not additional_shape_normals,
            'native Mesh additional BlendShape normal payload is unsupported')

    return dict(version=6, coordinate='Blender', source='',
                name=mesh['m_Name'].data, vertex_count=count,
                vertices=positions.reshape(-1).tolist(),
                normals=normals.reshape(-1).tolist(),
                tangents=tangents.reshape(-1).tolist(),
                colors=[] if colors is None else colors.reshape(-1).tolist(),
                uvs=uvs, indices=indices.tolist(), submeshes=submeshes,
                skin=skin, bindposes=bindposes, bone_hashes=bone_hashes,
                bone_paths=list(bone_paths), bone_index_paths=[],
                bone_sources=[], bone_source_candidates=[[] for _ in range(palette)],
                blend_vertices=blend_vertices, blend_frames=blend_frames,
                blend_channels=blend_channels, blend_weights=blend_weights,
                additional=[])
