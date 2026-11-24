"""
Tests the ATM exporter without 3ds Max:
  - writes a few models (a cube with two materials and an embedded texture, LODs, a collision model) with
    build_atm_file, then reads them back with a reader that follows the engine's loader (ModelFiles.cpp,
    ModelLoadATMFile) and checks what it gets
  - runs the Max-side code (export_atm) against a stand-in for pymxs, with a cube 'node'
  - checks the reader against existing .atm files in Exe\\Data, if given

Usage:  python test_atm_writer.py [output folder] [existing .atm files to parse...]
"""

import os
import struct
import sys
import types
import zlib

sys.path.insert( 0, os.path.dirname( os.path.abspath( __file__ ) ) )
import atm_export_max as atm


#--------------------------------------------------------------------------------- A reader that does what the engine's does

def read_atm( abFile ):
	nFileSize = len( abFile )
	uwCode, uwVersion, bHeaderSize, bChunkHeaderSize, bCompressed, bPad, ulUncompressed = struct.unpack_from( "<HHBBBBI", abFile, 0 )
	assert uwCode == 0x923B, "bad header code"
	abBody = abFile[ bHeaderSize: ]
	if bCompressed == 1:
		abBody = zlib.decompress( abBody )
		assert len( abBody ) == ulUncompressed, "uncompressed size mismatch"
		nFileSize = len( abBody ) + 12
	abBody = abBody + b"\0" * 12			# the loader adds zeros after the file

	axModels = []
	nBase = 0
	nSubModelType = 0
	while True:
		xModel = { "type": nSubModelType, "chunks": {} }
		nPos = nBase
		nProcessed = bHeaderSize
		while True:
			bCode, bDataNum, uwID, nElements, nSize = struct.unpack_from( "<BBHii", abBody, nPos )
			if bCode != 0x55 or uwID == 0xFF:
				break
			assert nProcessed + bChunkHeaderSize <= nFileSize, "chunk header past end"
			nPos += bChunkHeaderSize
			nProcessed += bChunkHeaderSize
			assert nElements >= 0 and nSize >= 0
			assert nProcessed + nElements * nSize <= nFileSize, "chunk 0x%X past end" % uwID
			xModel[ "chunks" ].setdefault( uwID, [] ).append( ( nElements, nSize, abBody[ nPos : nPos + nElements * nSize ] ) )
			nChunk = nElements * nSize
			if uwVersion > 1 and nChunk % 4:
				nChunk += 4 - nChunk % 4
			nPos += nChunk
			nProcessed += nChunk
		axModels.append( xModel )
		if bCode == 0x55 and uwID == 0xFF:
			nSubModelType = bDataNum
			nBase = nPos + bChunkHeaderSize
			continue
		break
	return( axModels )


def decode_model( xModel ):
	"""Turns one model's chunks into numbers, the way the loader's passes use them."""
	xChunks = xModel[ "chunks" ]
	xOut = {}
	nElements, nSize, abData = xChunks[ 0x1B ][0]
	( bType, bNumMats, uwPad, nVerts, ulID, nFaces, uwFlags, uwPad2, nNormals, bWheel, bPad, uwPad3, ulLockID, ulLockCode ) = struct.unpack_from( "<BBHiIiHHiBBHII", abData )
	assert nSize == 36
	xOut.update( type=bType, num_materials=bNumMats, num_verts=nVerts, num_faces=nFaces, num_normals=nNormals )

	_, _, abVerts = xChunks[ 0x02 ][0]
	xOut[ "positions" ] = [ struct.unpack_from( "<3f", abVerts, n * 12 ) for n in range( nVerts ) ]
	_, _, abNorms = xChunks[ 0x03 ][0]
	xOut[ "normals" ] = [ struct.unpack_from( "<3f", abNorms, n * 12 ) for n in range( nVerts ) ]
	if 0x05 in xChunks:
		_, _, abUVs = xChunks[ 0x05 ][0]
		xOut[ "uvs" ] = [ struct.unpack_from( "<2f", abUVs, n * 8 ) for n in range( nVerts ) ]
	if 0x04 in xChunks:
		_, _, abCols = xChunks[ 0x04 ][0]
		xOut[ "colours" ] = [ struct.unpack_from( "<I", abCols, n * 4 )[0] for n in range( nVerts ) ]
	_, nIndexSize, abIndices = xChunks[ 0x06 ][0]
	if nVerts >= 65536:
		xOut[ "faces" ] = [ struct.unpack_from( "<3I", abIndices, n * 12 ) for n in range( nFaces ) ]
	else:
		xOut[ "faces" ] = [ struct.unpack_from( "<3H", abIndices, n * 6 ) for n in range( nFaces ) ]
	for xFace in xOut[ "faces" ]:
		for nIndex in xFace:
			assert nIndex < nVerts, "index out of range"
	if 0x1A in xChunks:
		_, _, abAttribs = xChunks[ 0x1A ][0]
		xOut[ "face_materials" ] = list( bytearray( abAttribs[ :nFaces ] ) )

	# Texture material chunk, as ModelLoadProcessChunkTexMaterial reads it
	if 0x19 in xChunks:
		_, _, abMat = xChunks[ 0x19 ][0]
		bTotal, bHeaderSize = struct.unpack_from( "<BB", abMat, 0 )
		assert bTotal == bNumMats, "material count mismatch (the loader panics)"
		nRunner = 4
		nEmbedded = 0
		axMaterials = []
		for nMat in range( bTotal ):
			afCols = struct.unpack_from( "<16f", abMat, nRunner )
			( bAttrib, bNumTex, bBlend, bFlags, nDiffName, nDiffData, fPower, nNormData, bClone, bClone2, bNormName, bSpecName, nSpecData ) = \
				struct.unpack_from( "<BBBBiifiBBBBi", abMat, nRunner + 64 )
			nRunner += 92
			xMat = { "diffuse": afCols[0:4], "specular": afCols[4:8], "emissive": afCols[8:12], "ambient": afCols[12:16],
					 "blend": bBlend, "flags": bFlags, "power": fPower, "clone": bClone, "textures": [] }
			if bClone == 0:
				for nChan, ( nName, nData ) in enumerate( ( ( nDiffName, nDiffData ), ( bNormName, nNormData ), ( bSpecName, nSpecData ) ) ):
					if nName > 0 and nData > 0:
						szName = abMat[ nRunner : nRunner + nName ].split( b"\0" )[0].decode( "ascii" )
						assert abMat[ nRunner + nName - 1 ] == 0, "texture name not terminated"
						nRunner += nName
						xMat[ "textures" ].append( ( nChan, szName, abMat[ nRunner : nRunner + nData ] ) )
						nRunner += nData
						nEmbedded += 1
						if nEmbedded == bNumTex:
							break
			axMaterials.append( xMat )
		assert nRunner == len( abMat ), "texture material chunk: read %d of %d bytes" % ( nRunner, len( abMat ) )
		xOut[ "materials" ] = axMaterials
	if 0x16 in xChunks:
		_, _, abInfo = xChunks[ 0x16 ][0]
		xOut[ "creator" ] = abInfo[ 8: ].split( b"\0" )[0].decode( "ascii" )
	if 0x17 in xChunks:
		_, _, abLOD = xChunks[ 0x17 ][0]
		xOut[ "lod" ] = struct.unpack_from( "<2f", abLOD )
	return( xOut )


#--------------------------------------------------------------------------------- Writer tests

def make_cube( fSize, axMaterials ):
	xMesh = atm.AtmMesh()
	xMesh.materials = axMaterials
	axCorners = [ ( x, y, z ) for z in ( 0.0, fSize ) for y in ( 0.0, fSize ) for x in ( 0.0, fSize ) ]
	axQuads = [ ( 0, 2, 3, 1, ( 0, 0, -1 ) ), ( 4, 5, 7, 6, ( 0, 0, 1 ) ), ( 0, 1, 5, 4, ( 0, -1, 0 ) ),
				( 2, 6, 7, 3, ( 0, 1, 0 ) ), ( 0, 4, 6, 2, ( -1, 0, 0 ) ), ( 1, 3, 7, 5, ( 1, 0, 0 ) ) ]
	for nQuad, ( nA, nB, nC, nD, xNormal ) in enumerate( axQuads ):
		nBase = len( xMesh.positions )
		for nCorner, nIndex in enumerate( ( nA, nB, nC, nD ) ):
			xMesh.positions.append( axCorners[ nIndex ] )
			xMesh.normals.append( xNormal )
			xMesh.uvs.append( ( ( 0, 1, 1, 0 )[ nCorner ], ( 0, 0, 1, 1 )[ nCorner ] ) )
		xMesh.faces += [ ( nBase, nBase + 1, nBase + 2 ), ( nBase, nBase + 2, nBase + 3 ) ]
		xMesh.face_materials += [ nQuad % len( axMaterials ) ] * 2
	return( xMesh )


def test_writer( szOutDir, szTexture ):
	xTextured = atm.AtmMaterial( "Textured" )
	xTextured.textures[ atm.TEX_DIFFUSE ] = szTexture
	xRed = atm.AtmMaterial( "Red" )
	xRed.diffuse = ( 1.0, 0.0, 0.0, 1.0 )
	xRed.use_colours = True
	xRed.double_sided = True
	xSharing = atm.AtmMaterial( "Same texture" )		# should share the first material's texture
	xSharing.textures[ atm.TEX_DIFFUSE ] = szTexture
	xNormalMapped = atm.AtmMaterial( "Normal mapped" )
	xNormalMapped.textures[ atm.TEX_DIFFUSE ] = szTexture
	xNormalMapped.textures[ atm.TEX_NORMAL ] = szTexture
	xNormalMapped.textures[ atm.TEX_SPECULAR ] = szTexture
	abTexture = open( szTexture, "rb" ).read()

	for bCompress in ( False, True ):
		xBase = make_cube( 2.0, [ xTextured, xRed, xSharing, xNormalMapped ] )
		alWarnings = []
		abFile = atm.build_atm_file( xBase, { "compress": bCompress, "creator_info": "Max exporter test" },
									 xMediumLOD=make_cube( 2.0, [ xRed ] ), xLowLOD=make_cube( 2.0, [ xRed ] ),
									 xCollision=make_cube( 2.2, [ atm.AtmMaterial() ] ), alWarnings=alWarnings )
		szName = os.path.join( szOutDir, "maxexport_test%s.atm" % ( "_compressed" if bCompress else "" ) )
		open( szName, "wb" ).write( abFile )
		assert not alWarnings, alWarnings

		axModels = read_atm( abFile )
		assert [ xModel[ "type" ] for xModel in axModels ] == [ 0, 7, 5, 6 ], [ xModel[ "type" ] for xModel in axModels ]
		xMain = decode_model( axModels[0] )
		assert xMain[ "num_verts" ] == 24 and xMain[ "num_faces" ] == 12 and xMain[ "num_materials" ] == 4
		assert xMain[ "positions" ][5] == ( 2.0, 0.0, 2.0 ), xMain[ "positions" ][5]		# second corner of the top face
		assert xMain[ "face_materials" ] == [ 0, 0, 1, 1, 2, 2, 3, 3, 0, 0, 1, 1 ]
		assert xMain[ "creator" ] == "Max exporter test"
		assert xMain[ "lod" ] == ( 50.0, 150.0 )
		axMats = xMain[ "materials" ]
		assert axMats[0][ "textures" ] == [ ( 0, os.path.basename( szTexture ), abTexture ) ]
		assert axMats[1][ "flags" ] == 3 and axMats[1][ "diffuse" ] == ( 1.0, 0.0, 0.0, 1.0 ) and axMats[1][ "textures" ] == []
		assert axMats[2][ "clone" ] == 1 and axMats[2][ "textures" ] == []
		assert [ xTex[0] for xTex in axMats[3][ "textures" ] ] == [ 0, 1, 2 ]
		for xModel in axModels[ 1: ]:
			xSub = decode_model( xModel )
			assert xSub[ "num_faces" ] == 12 and xSub[ "num_materials" ] == 1
		print( "ok  %s (%d bytes)" % ( szName, len( abFile ) ) )

	# A big model needs 32-bit indices
	xBig = atm.AtmMesh()
	xBig.materials = [ atm.AtmMaterial() ]
	for nTri in range( 22000 ):
		nBase = len( xBig.positions )
		for nCorner in range( 3 ):
			xBig.positions.append( ( float( nTri ), float( nCorner ), 0.0 ) )
			xBig.normals.append( ( 0.0, 0.0, 1.0 ) )
			xBig.uvs.append( ( 0.0, 0.0 ) )
		xBig.faces.append( ( nBase, nBase + 1, nBase + 2 ) )
		xBig.face_materials.append( 0 )
	xDecoded = decode_model( read_atm( atm.build_atm_file( xBig ) )[0] )
	assert xDecoded[ "num_verts" ] == 66000 and xDecoded[ "faces" ][ -1 ] == ( 65997, 65998, 65999 )
	print( "ok  32-bit indices" )


#--------------------------------------------------------------------------------- Max side, against a stand-in for pymxs

class P3( object ):
	def __init__( self, x, y, z ):
		self.x, self.y, self.z = x, y, z


class Colour( object ):
	def __init__( self, r, g, b ):
		self.r, self.g, self.b = r, g, b


class FakeClass( object ):
	def __init__( self, szName ):
		self.szName = szName

	def __str__( self ):
		return( self.szName )


class FakeTriMesh( object ):
	def __init__( self, axVerts, axFaces, axUVs, axUVFaces, anMatIDs ):
		self.axVerts, self.axFaces, self.axUVs, self.axUVFaces, self.anMatIDs = axVerts, axFaces, axUVs, axUVFaces, anMatIDs


class FakeMatrix( object ):
	def __init__( self, axRows ):
		self.row1, self.row2, self.row3, self.row4 = [ P3( *xRow ) for xRow in axRows ]


class FakeNode( object ):
	pass


class FakeMeshop( object ):
	def getMapSupport( self, xMesh, nChannel ):
		return( nChannel == 1 )

	def getNumMapVerts( self, xMesh, nChannel ):
		return( len( xMesh.axUVs ) )

	def getMapVert( self, xMesh, nChannel, nVert ):
		return( P3( xMesh.axUVs[ nVert - 1 ][0], xMesh.axUVs[ nVert - 1 ][1], 0.0 ) )

	def getMapFace( self, xMesh, nChannel, nFace ):
		return( P3( *[ n + 1 for n in xMesh.axUVFaces[ nFace - 1 ] ] ) )

	def getFaceRNormals( self, xMesh, nFace ):
		raise RuntimeError( "not in this stand-in - use the smoothing group fallback" )


def make_fake_rt( xNode ):
	xRT = types.SimpleNamespace()
	xRT.meshop = FakeMeshop()
	xRT.units = types.SimpleNamespace( SystemType="#inches", SystemScale=1.0 )
	xRT.selection = [ xNode ]
	xRT.objects = [ xNode ]
	xRT.TriMeshGeometry = "TriMeshGeometry"
	xRT.maxFilePath = ""
	xRT.superClassOf = lambda xObj: FakeClass( "GeometryClass" )
	xRT.classOf = lambda xObj: FakeClass( getattr( xObj, "szClass", "Editable_mesh" ) )
	xRT.canConvertTo = lambda xObj, xClass: True
	xRT.snapshotAsMesh = lambda xObj: xObj.xMesh
	xRT.getNumVerts = lambda xMesh: len( xMesh.axVerts )
	xRT.getNumFaces = lambda xMesh: len( xMesh.axFaces )
	xRT.getVert = lambda xMesh, n: P3( *xMesh.axVerts[ n - 1 ] )
	xRT.getFace = lambda xMesh, n: P3( *[ nV + 1 for nV in xMesh.axFaces[ n - 1 ] ] )
	xRT.getFaceMatID = lambda xMesh, n: xMesh.anMatIDs[ n - 1 ]
	xRT.getFaceSmoothGroup = lambda xMesh, n: 0
	xRT.getHandleByAnim = lambda xObj: id( xObj )
	xRT.inverse = lambda xMatrix: xMatrix
	xRT.free = lambda xObj: None
	xRT.mapPaths = types.SimpleNamespace( getFullFilePath=lambda szPath: "" )

	def _fail( *args ):
		raise RuntimeError( "no progress bar here" )
	xRT.progressStart = _fail
	return( xRT )


def test_max_side( szOutDir, szTexture ):
	# A 10 inch box from (0,0,0) to (10,10,10), Max winding (anticlockwise seen from outside), with a Multi/Sub material
	axVerts = [ ( x, y, z ) for z in ( 0.0, 10.0 ) for y in ( 0.0, 10.0 ) for x in ( 0.0, 10.0 ) ]
	axQuads = [ ( 0, 2, 3, 1 ), ( 4, 5, 7, 6 ), ( 0, 1, 5, 4 ), ( 2, 6, 7, 3 ), ( 0, 4, 6, 2 ), ( 1, 3, 7, 5 ) ]
	axFaces = []
	axUVFaces = []
	for nA, nB, nC, nD in axQuads:
		axFaces += [ ( nA, nB, nC ), ( nA, nC, nD ) ]
		axUVFaces += [ ( 0, 1, 2 ), ( 0, 2, 3 ) ]
	xMesh = FakeTriMesh( axVerts, axFaces, [ ( 0, 0 ), ( 1, 0 ), ( 1, 1 ), ( 0, 1 ) ], axUVFaces, [ 1, 1, 2, 2 ] * 3 )

	xBitmap = types.SimpleNamespace( szClass="Bitmaptexture", filename=szTexture )
	xStandard = types.SimpleNamespace( szClass="Standardmaterial", name="Brick", diffuse=Colour( 150, 150, 150 ), diffuseMap=xBitmap,
									   diffuseMapEnable=True, opacity=100.0, twoSided=False, specularLevel=0.0, glossiness=10.0,
									   specular=Colour( 229, 229, 229 ), useSelfIllumColor=False, selfIllumAmount=0.0 )
	xGlass = types.SimpleNamespace( szClass="Standardmaterial", name="Glass", diffuse=Colour( 0, 128, 255 ), opacity=50.0,
									twoSided=True, specularLevel=50.0, glossiness=40.0, specular=Colour( 255, 255, 255 ),
									useSelfIllumColor=False, selfIllumAmount=0.0 )
	xMulti = types.SimpleNamespace( szClass="Multimaterial", name="Multi", materialIDList=[ 1, 2 ], materialList=[ xStandard, xGlass ] )

	xNode = FakeNode()
	xNode.name = "Box001"
	xNode.isHidden = False
	xNode.xMesh = xMesh
	xNode.material = xMulti
	xNode.wirecolor = Colour( 255, 0, 0 )
	xNode.transform = FakeMatrix( [ ( 1, 0, 0 ), ( 0, 1, 0 ), ( 0, 0, 1 ), ( 0, 0, 0 ) ] )

	atm.rt = make_fake_rt( xNode )
	szFile = os.path.join( szOutDir, "maxexport_fakemax.atm" )
	szSummary, alWarnings = atm.export_atm( szFile, { "embed_textures": True } )
	print( szSummary.replace( "\n", " | " ) )
	assert not alWarnings, alWarnings

	xModel = decode_model( read_atm( open( szFile, "rb" ).read() )[0] )
	assert xModel[ "num_verts" ] == 24 and xModel[ "num_faces" ] == 12 and xModel[ "num_materials" ] == 2
	# 10 inches = 0.254 m, and X mirrored
	afX = sorted( set( round( xPos[0], 4 ) for xPos in xModel[ "positions" ] ) )
	afZ = sorted( set( round( xPos[2], 4 ) for xPos in xModel[ "positions" ] ) )
	assert afX == [ -0.254, 0.0 ] and afZ == [ 0.0, 0.254 ], ( afX, afZ )
	# Every triangle must be a D3D front face seen from outside: (B-A)x(C-A), as D3DX works out face normals, points
	# the same way as the stored normal, and away from the box's centre
	for xFace in xModel[ "faces" ]:
		xA, xB, xC = [ xModel[ "positions" ][ n ] for n in xFace ]
		xGeom = atm._cross( atm._sub( xB, xA ), atm._sub( xC, xA ) )
		xStored = xModel[ "normals" ][ xFace[0] ]
		fDot = xGeom[0] * xStored[0] + xGeom[1] * xStored[1] + xGeom[2] * xStored[2]
		assert fDot > 0.0, ( xFace, xGeom, xStored )
		# and points away from the box's centre
		xCentre = ( -0.127, 0.127, 0.127 )
		xMid = tuple( ( xA[n] + xB[n] + xC[n] ) / 3.0 - xCentre[n] for n in range( 3 ) )
		assert xMid[0] * xStored[0] + xMid[1] * xStored[1] + xMid[2] * xStored[2] > 0.0
	# V flipped
	assert all( 0.0 <= xUV[1] <= 1.0 for xUV in xModel[ "uvs" ] )
	axMats = xModel[ "materials" ]
	assert axMats[0][ "flags" ] == 0 and axMats[0][ "textures" ][0][1] == os.path.basename( szTexture )
	assert axMats[1][ "blend" ] == atm.BLEND_ALPHA_NO_CUTOFF and axMats[1][ "flags" ] == 3
	assert abs( axMats[1][ "diffuse" ][3] - 0.5 ) < 1.0e-6
	print( "ok  %s" % szFile )


if __name__ == "__main__":
	szOutDir = sys.argv[1] if len( sys.argv ) > 1 else os.path.dirname( os.path.abspath( __file__ ) )
	szRepo = os.path.abspath( os.path.join( os.path.dirname( os.path.abspath( __file__ ) ), "..", ".." ) )
	szTexture = os.path.join( szRepo, "Exe", "Data", "Samples", "ballsprite2.png" )
	for szExisting in sys.argv[ 2: ]:
		axModels = read_atm( open( szExisting, "rb" ).read() )
		for xModel in axModels:
			szChunks = " ".join( "%X" % n for n in sorted( xModel[ "chunks" ] ) )
			if 0x1B in xModel[ "chunks" ] and 0x02 in xModel[ "chunks" ]:
				xDecoded = decode_model( xModel )
				print( "read %s: sub-model type %d, %d verts, %d faces, %d materials, chunks %s" % (
					os.path.basename( szExisting ), xModel[ "type" ], xDecoded[ "num_verts" ], xDecoded[ "num_faces" ], xDecoded[ "num_materials" ], szChunks ) )
			else:
				print( "read %s: sub-model type %d, chunks %s (older layout, not decoded)" % ( os.path.basename( szExisting ), xModel[ "type" ], szChunks ) )
	test_writer( szOutDir, szTexture )
	test_max_side( szOutDir, szTexture )
	print( "All passed" )
