extends RefCounted
## Small original chamfered-box mesh factory. Exact outer dimensions stay unchanged.
## Shared immutable meshes keep repeated architectural and equipment pieces cheap.
static var _cache: Dictionary = {}

static func bevel_box(size: Vector3, chamfer: float) -> ArrayMesh:
	var b := clampf(chamfer, 0.0001, minf(size.x,minf(size.y,size.z))*0.45)
	var key := Vector4(size.x,size.y,size.z,b)
	if _cache.has(key):
		return _cache[key]
	var half := size * 0.5
	var inset := half - Vector3.ONE * b
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	# Six broad faces, twelve edge bevels and eight corner chamfers.
	for axis in 3:
		var j := (axis+1)%3
		var k := (axis+2)%3
		for sign_value in [-1,1]:
			var pts: Array[Vector3] = []
			for pair in [Vector2(-1,-1),Vector2(1,-1),Vector2(1,1),Vector2(-1,1)]:
				var p := Vector3.ZERO
				p[axis] = half[axis]*sign_value
				p[j] = inset[j]*pair.x
				p[k] = inset[k]*pair.y
				pts.append(p)
			var n := Vector3.ZERO
			n[axis] = sign_value
			_face(st,pts,n)
	for axis in 3:
		var j := (axis+1)%3
		var k := (axis+2)%3
		for s in [-1,1]:
			for t in [-1,1]:
				var p := Vector3.ZERO
				p[axis] = -inset[axis]
				p[j] = half[j]*s
				p[k] = inset[k]*t
				var q := p
				q[j] = inset[j]*s
				q[k] = half[k]*t
				var r := q
				r[axis] = inset[axis]
				var u := p
				u[axis] = inset[axis]
				var n := Vector3.ZERO
				n[j] = s
				n[k] = t
				_face(st,[p,q,r,u],n.normalized())
	for x in [-1,1]:
		for y in [-1,1]:
			for z in [-1,1]:
				var signs := Vector3(x,y,z)
				var points: Array[Vector3] = []
				for axis in 3:
					var p := inset*signs
					p[axis] = half[axis]*signs[axis]
					points.append(p)
				_face(st,points,signs.normalized())
	var mesh := st.commit()
	_cache[key] = mesh
	return mesh

static func _face(st: SurfaceTool, points: Array, normal: Vector3) -> void:
	# Godot's front faces use clockwise winding.
	if (points[2]-points[0]).cross(points[1]-points[0]).dot(normal)<0:
		points.reverse()
	var u := Vector3.UP.cross(normal)
	if u.length_squared()<0.01:
		u=Vector3.RIGHT
	u=u.normalized()
	var v := normal.cross(u)
	for i in range(1,points.size()-1):
		for p: Vector3 in [points[0],points[i],points[i+1]]:
			st.set_normal(normal)
			st.set_uv(Vector2(p.dot(u),p.dot(v)))
			st.set_tangent(Plane(u.x,u.y,u.z,1.0))
			st.add_vertex(p)
