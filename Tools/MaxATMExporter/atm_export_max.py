"""
ATM exporter for 3ds Max
------------------------
Writes the selected (or all visible) geometry in the scene to an Antiquated .atm model file.
See README.md in this folder for how to install and use it, and ATMFormat.md at the repo root for the format.

Run it from 3ds Max with Scripting > Run Script... (pick this file) and a dialog opens.
It can also be used from other scripts:

    import atm_export_max
    atm_export_max.export_atm( r"C:\\path\\model.atm" )                 # selection, default options
    atm_export_max.export_atm( r"C:\\path\\model.atm", { "embed_textures": False } )

Needs 3ds Max 2022 or later (Python 3, pymxs). The dialog uses PySide6 (Max 2025+) or PySide2.

The part of this file that writes the .atm (AtmMesh, AtmMaterial, build_atm_file) doesn't need Max,
so it can be tested on its own - see test_atm_writer.py.
"""

import math
import os
import random
import struct
import time
import zlib

try:
	from pymxs import runtime as rt
except ImportError:		# Outside Max (e.g. the writer test)
	rt = None


EXPORTER_VERSION = "1.0"

#--------------------------------------------------------------------------------- ATM constants (ModelFiles.h)

ATM_FILE_HEADER_CODE = 0x923B
ATM_FILE_VERSION_NUM = 2
ATM_CHUNK_HEADER_CODE = 0x55
ATM_FILE_HEADER_SIZE = 12
ATM_CHUNK_HEADER_SIZE = 12

CHUNKID_VERTS = 0x02
CHUNKID_NORMALS = 0x03
CHUNKID_COLOURS = 0x04
CHUNKID_UVS = 0x05
CHUNKID_INDICES = 0x06
CHUNKID_CREATOR_INFO = 0x16
CHUNKID_LOD_DATA = 0x17
CHUNKID_TEXMATERIAL = 0x19
CHUNKID_ATTRIBUTEDATA = 0x1A
CHUNKID_BASIC_CONTENTS = 0x1B
CHUNKID_MODEL_SEPARATOR = 0xFF

# The 'chunk data num' of a separator says what the sub-model that follows it is
SUBMODEL_MEDIUM_LOD = 5
SUBMODEL_LOW_LOD = 6
SUBMODEL_COLLISION = 7

MODEL_TYPE_STATIC_MESH = 0

# ModelMaterialData::eBLEND_TYPES
BLEND_NONE = 0
BLEND_ALPHA = 1
BLEND_ADDITIVE_ALPHA = 2
BLEND_ALPHA_NO_CUTOFF = 7

# Texture Material flags
MATFLAG_USE_COLOURS = 0x1		# Use this material's colours and blend type (otherwise they're ignored)
MATFLAG_DOUBLE_SIDED = 0x2

MAX_MATERIALS = 255				# Materials are numbered with a byte per face
MAX_CREATOR_INFO_LEN = 75		# The engine copies it into a 76 byte buffer

TEX_DIFFUSE = 0
TEX_NORMAL = 1
TEX_SPECULAR = 2

# The image formats D3DX9 can load. Anything else embedded in the model would fail to load in the game.
SUPPORTED_TEXTURE_EXTENSIONS = ( ".bmp", ".dds", ".dib", ".hdr", ".jpg", ".jpeg", ".pfm", ".png", ".ppm", ".tga" )

DEFAULT_OPTIONS = {
	"selected_only": True,			# else all visible geometry
	"units": "metres",				# "metres" (convert from the scene's system units) or "system" (no conversion)
	"scale": 1.0,					# extra multiplier on top of the unit conversion
	"origin": "world",				# "world" or "pivot" (the first exported object's pivot and orientation)
	"mirror_x": True,				# negate X and reverse the winding, as ModelConverter's FBX import does
	"embed_textures": True,
	"vertex_colours": False,
	"compress": True,
	"use_name_suffixes": True,		# _LOD1 / _LOD2 / _Collision objects become sub-models
	"lod_medium_distance": 50.0,	# beyond this the medium LOD is drawn (game units)
	"lod_low_distance": 150.0,		# beyond this the low LOD is drawn
	"always_use_colours": False,	# set the 'use colours' flag on every material, not just where it's needed
	"creator_info": "",
}


class AtmExportError( Exception ):
	pass


#--------------------------------------------------------------------------------- Format-only data (no Max needed)

class AtmMaterial( object ):
	"""One entry of the Texture Material chunk. Colours are (r,g,b,a) floats; textures are file paths or None."""

	def __init__( self, name="" ):
		self.name = name
		self.diffuse = ( 1.0, 1.0, 1.0, 1.0 )
		self.specular = ( 0.0, 0.0, 0.0, 1.0 )
		self.emissive = ( 0.0, 0.0, 0.0, 1.0 )
		self.ambient = ( 1.0, 1.0, 1.0, 1.0 )
		self.specular_power = 0.0
		self.blend_type = BLEND_NONE
		self.use_colours = False
		self.double_sided = False
		self.textures = [ None, None, None ]		# diffuse, normal map, specular map

	def flags( self ):
		ulFlags = 0
		if self.use_colours:
			ulFlags |= MATFLAG_USE_COLOURS
		if self.double_sided:
			ulFlags |= MATFLAG_DOUBLE_SIDED
		return( ulFlags )


class AtmMesh( object ):
	"""
	One model (base, LOD or collision) ready to write, already in ATM space.
	positions / normals are (x,y,z) tuples, uvs (u,v), colours 0xAARRGGBB ints (or None for no colour chunk),
	faces (a,b,c) vertex indices, face_materials one material number per face.
	"""

	def __init__( self ):
		self.positions = []
		self.normals = []
		self.uvs = []
		self.colours = None
		self.faces = []
		self.face_materials = []
		self.materials = []


def _pad4( abData ):
	nPad = ( -len( abData ) ) % 4
	if nPad:
		return( abData + ( b"\0" * nPad ) )
	return( abData )


def _chunk( nChunkID, nNumElements, nSizeOfElement, abData, nDataNum=0 ):
	if len( abData ) != nNumElements * nSizeOfElement:
		raise AtmExportError( "Internal error: chunk 0x%X is %d bytes, expected %d" % ( nChunkID, len( abData ), nNumElements * nSizeOfElement ) )
	abHeader = struct.pack( "<BBHii", ATM_CHUNK_HEADER_CODE, nDataNum, nChunkID, nNumElements, nSizeOfElement )
	return( abHeader + _pad4( abData ) )


def _separator( nSubModelType ):
	return( struct.pack( "<BBHii", ATM_CHUNK_HEADER_CODE, nSubModelType, CHUNKID_MODEL_SEPARATOR, 0, 0 ) )


def _texture_name_bytes( szPath, nMaxLen ):
	"""The name stored with an embedded texture: its file name (no folders), zero terminated, at most nMaxLen bytes in all."""
	szName = os.path.basename( szPath )
	abName = szName.encode( "ascii", "replace" )
	if len( abName ) + 1 > nMaxLen:
		szBase, szExt = os.path.splitext( szName )
		abExt = szExt.encode( "ascii", "replace" )
		abName = szBase.encode( "ascii", "replace" )[ : nMaxLen - 1 - len( abExt ) ] + abExt
	return( abName + b"\0" )


def _build_texmaterial_chunk( xMesh, bEmbedTextures, alWarnings ):
	abMaterials = []
	abTextureData = []
	axLoadedFiles = {}
	nTotalTextures = 0
	aszDiffuseOwner = {}		# diffuse path -> number of the first material that embeds it alone

	for nMat, xMat in enumerate( xMesh.materials ):
		aEntries = [ None, None, None ]		# (name bytes, data bytes) per channel
		if bEmbedTextures:
			for nChan in range( 3 ):
				szPath = xMat.textures[ nChan ]
				if not szPath:
					continue
				if szPath not in axLoadedFiles:
					abFile = None
					try:
						with open( szPath, "rb" ) as pFile:
							abFile = pFile.read()
					except ( IOError, OSError ):
						alWarnings.append( "Couldn't read texture '%s' (material '%s') - not embedded" % ( szPath, xMat.name ) )
					axLoadedFiles[ szPath ] = abFile
				abFile = axLoadedFiles[ szPath ]
				if abFile:
					# The normal and specular map name sizes are a byte
					nMaxName = 0x7FFFFFFF if nChan == TEX_DIFFUSE else 255
					aEntries[ nChan ] = ( _texture_name_bytes( szPath, nMaxName ), abFile )

		# A material whose only texture is a diffuse one some earlier material embeds on its own shares it instead.
		# (A sharing material can't have textures of its own: the loader reads none for it.)
		nClone = 0
		if ( aEntries[ TEX_DIFFUSE ] is not None ) and ( aEntries[ TEX_NORMAL ] is None ) and ( aEntries[ TEX_SPECULAR ] is None ):
			szDiffuse = xMat.textures[ TEX_DIFFUSE ]
			if szDiffuse in aszDiffuseOwner:
				nClone = aszDiffuseOwner[ szDiffuse ] + 1
				aEntries[ TEX_DIFFUSE ] = None
			else:
				aszDiffuseOwner[ szDiffuse ] = nMat

		def _sizes( xEntry ):
			if xEntry is None:
				return( 0, 0 )
			return( len( xEntry[0] ), len( xEntry[1] ) )

		nDiffName, nDiffData = _sizes( aEntries[ TEX_DIFFUSE ] )
		nNormName, nNormData = _sizes( aEntries[ TEX_NORMAL ] )
		nSpecName, nSpecData = _sizes( aEntries[ TEX_SPECULAR ] )

		abMaterials.append( ( nMat, xMat, nClone, nDiffName, nDiffData, nNormName, nNormData, nSpecName, nSpecData, aEntries ) )
		nTotalTextures += sum( 1 for xEntry in aEntries if xEntry is not None )

	# 'Number of textures' : the engine counts embedded textures across the whole model and stops reading a material's
	# channels when its running count reaches this, so it must be the model's total (as ModelConverter writes it).
	# 0 means 'never stop early', which is right too, so use that if the total doesn't fit in the byte.
	nNumTexturesField = nTotalTextures if nTotalTextures <= 255 else 0

	abOut = [ struct.pack( "<BBBB", len( xMesh.materials ), 4, 0, 0 ) ]
	for ( nMat, xMat, nClone, nDiffName, nDiffData, nNormName, nNormData, nSpecName, nSpecData, aEntries ) in abMaterials:
		abOut.append( struct.pack( "<4f4f4f4f", *( tuple( xMat.diffuse ) + tuple( xMat.specular ) + tuple( xMat.emissive ) + tuple( xMat.ambient ) ) ) )
		abOut.append( struct.pack( "<BBBBiifiBBBBi",
									nMat, nNumTexturesField, xMat.blend_type, xMat.flags(),
									nDiffName, nDiffData,
									float( xMat.specular_power ),
									nNormData,
									nClone, 0, nNormName, nSpecName,
									nSpecData ) )
		for xEntry in aEntries:
			if xEntry is not None:
				abOut.append( xEntry[0] )
				abOut.append( xEntry[1] )

	abData = b"".join( abOut )
	return( _chunk( CHUNKID_TEXMATERIAL, 1, len( abData ), abData ) )


def _build_model_chunks( xMesh, xOptions, alWarnings, bIsBase, xLODDistances ):
	nNumVerts = len( xMesh.positions )
	nNumFaces = len( xMesh.faces )
	nNumMaterials = max( 1, len( xMesh.materials ) )
	abChunks = []

	if nNumVerts == 0 or nNumFaces == 0:
		raise AtmExportError( "A model has no faces to export" )
	if len( xMesh.materials ) > MAX_MATERIALS:
		raise AtmExportError( "Too many materials (%d) - an .atm model can have at most %d" % ( len( xMesh.materials ), MAX_MATERIALS ) )
	if len( xMesh.materials ) == 0:
		xMesh.materials = [ AtmMaterial( "Default" ) ]

	# Basic contents (ATM_BASIC_CONTENTS, 36 bytes)
	ulUniqueID = ( int( time.time() ) & 0xFFFF ) | ( ( random.randint( 0, 0xFFFF ) ) << 16 )
	abBasic = struct.pack( "<BBHiIiHHiBBHII",
							MODEL_TYPE_STATIC_MESH, nNumMaterials, 0,
							nNumVerts, ulUniqueID, nNumFaces,
							0, 0,
							nNumVerts,
							0, 0, 0,
							0, 0 )
	abChunks.append( _chunk( CHUNKID_BASIC_CONTENTS, 1, len( abBasic ), abBasic ) )

	abChunks.append( _chunk( CHUNKID_VERTS, nNumVerts, 12, b"".join( struct.pack( "<3f", *xPos ) for xPos in xMesh.positions ) ) )
	abChunks.append( _chunk( CHUNKID_NORMALS, nNumVerts, 12, b"".join( struct.pack( "<3f", *xNorm ) for xNorm in xMesh.normals ) ) )
	if xMesh.colours is not None:
		abChunks.append( _chunk( CHUNKID_COLOURS, nNumVerts, 4, b"".join( struct.pack( "<I", ulCol & 0xFFFFFFFF ) for ulCol in xMesh.colours ) ) )
	abChunks.append( _chunk( CHUNKID_UVS, nNumVerts, 8, b"".join( struct.pack( "<2f", *xUV ) for xUV in xMesh.uvs ) ) )

	# 16 bit indices unless there are too many vertices (the loader picks by the same test)
	if nNumVerts < 65536:
		abChunks.append( _chunk( CHUNKID_INDICES, nNumFaces, 6, b"".join( struct.pack( "<3H", *xFace ) for xFace in xMesh.faces ) ) )
	else:
		abChunks.append( _chunk( CHUNKID_INDICES, nNumFaces, 12, b"".join( struct.pack( "<3I", *xFace ) for xFace in xMesh.faces ) ) )

	if bIsBase and xOptions.get( "creator_info" ):
		abInfo = xOptions[ "creator_info" ].encode( "ascii", "replace" )[ : MAX_CREATOR_INFO_LEN ]
		abCreator = struct.pack( "<IBBBB", 0, 0, 0, 0, 0 ) + abInfo + b"\0"
		abChunks.append( _chunk( CHUNKID_CREATOR_INFO, 1, len( abCreator ), abCreator ) )

	if xLODDistances is not None:
		abLOD = struct.pack( "<fffBBBB", xLODDistances[0], xLODDistances[1], 0.0, 0, 0, 0, 0 )
		abChunks.append( _chunk( CHUNKID_LOD_DATA, 1, len( abLOD ), abLOD ) )

	abChunks.append( _build_texmaterial_chunk( xMesh, xOptions.get( "embed_textures", True ), alWarnings ) )
	abChunks.append( _chunk( CHUNKID_ATTRIBUTEDATA, nNumFaces, 1, bytes( bytearray( xMesh.face_materials ) ) ) )

	return( b"".join( abChunks ) )


def build_atm_file( xBase, xOptions=None, xMediumLOD=None, xLowLOD=None, xCollision=None, alWarnings=None ):
	"""Returns the bytes of a complete .atm file for the given AtmMesh(es)."""
	xOptions = dict( DEFAULT_OPTIONS, **( xOptions or {} ) )
	if alWarnings is None:
		alWarnings = []

	xLODDistances = None
	if xMediumLOD is not None or xLowLOD is not None:
		fMedium = float( xOptions[ "lod_medium_distance" ] )
		fLow = float( xOptions[ "lod_low_distance" ] )
		# The engine (ModelSelectLODToUse) draws the base model up to the first distance, the medium LOD up to the
		# second and the low LOD beyond it
		if xMediumLOD is None:
			fMedium = fLow		# no distance at which the missing medium LOD would be drawn
		elif xLowLOD is None:
			fLow = 1.0e9		# never reach for a low LOD that isn't there
		xLODDistances = ( fMedium, fLow )

	abBody = [ _build_model_chunks( xBase, xOptions, alWarnings, True, xLODDistances ) ]
	# The collision model goes straight after the base model: the loader attaches it to the level before it
	if xCollision is not None:
		abBody.append( _separator( SUBMODEL_COLLISION ) )
		abBody.append( _build_model_chunks( xCollision, dict( xOptions, embed_textures=False ), alWarnings, False, None ) )
	if xMediumLOD is not None:
		abBody.append( _separator( SUBMODEL_MEDIUM_LOD ) )
		abBody.append( _build_model_chunks( xMediumLOD, xOptions, alWarnings, False, None ) )
	if xLowLOD is not None:
		abBody.append( _separator( SUBMODEL_LOW_LOD ) )
		abBody.append( _build_model_chunks( xLowLOD, xOptions, alWarnings, False, None ) )
	abBody = b"".join( abBody )

	bCompressed = 0
	ulUncompressedSize = 0
	if xOptions.get( "compress", True ):
		abCompressed = zlib.compress( abBody, 9 )
		if len( abCompressed ) < len( abBody ):
			bCompressed = 1
			ulUncompressedSize = len( abBody )
			abBody = abCompressed

	abHeader = struct.pack( "<HHBBBBI", ATM_FILE_HEADER_CODE, ATM_FILE_VERSION_NUM, ATM_FILE_HEADER_SIZE, ATM_CHUNK_HEADER_SIZE,
							bCompressed, 0, ulUncompressedSize )
	return( abHeader + abBody )


class AtmMeshBuilder( object ):
	"""Collects triangles corner by corner, sharing vertices whose position, normal, UV and colour all match."""

	def __init__( self ):
		self.xMesh = AtmMesh()
		self.xVertexLookup = {}
		self.xMaterialLookup = {}
		self.bHasColours = False

	def add_material( self, xKey, fnMakeMaterial ):
		if xKey not in self.xMaterialLookup:
			if len( self.xMesh.materials ) >= MAX_MATERIALS:
				raise AtmExportError( "Too many materials - an .atm model can have at most %d" % MAX_MATERIALS )
			self.xMaterialLookup[ xKey ] = len( self.xMesh.materials )
			self.xMesh.materials.append( fnMakeMaterial() )
		return( self.xMaterialLookup[ xKey ] )

	def add_vertex( self, xPos, xNormal, xUV, ulColour ):
		xKey = ( round( xPos[0], 6 ), round( xPos[1], 6 ), round( xPos[2], 6 ),
				 round( xNormal[0], 4 ), round( xNormal[1], 4 ), round( xNormal[2], 4 ),
				 round( xUV[0], 6 ), round( xUV[1], 6 ), ulColour )
		nIndex = self.xVertexLookup.get( xKey )
		if nIndex is None:
			nIndex = len( self.xMesh.positions )
			self.xVertexLookup[ xKey ] = nIndex
			self.xMesh.positions.append( xPos )
			self.xMesh.normals.append( xNormal )
			self.xMesh.uvs.append( xUV )
			if self.xMesh.colours is None:
				self.xMesh.colours = []
			self.xMesh.colours.append( ulColour )
		return( nIndex )

	def add_face( self, anCorners, nMaterial ):
		self.xMesh.faces.append( tuple( anCorners ) )
		self.xMesh.face_materials.append( nMaterial )

	def finish( self, bKeepColours ):
		if not bKeepColours:
			self.xMesh.colours = None
		return( self.xMesh )


#--------------------------------------------------------------------------------- Small maths helpers

def _normalise( xVec ):
	fLen = math.sqrt( xVec[0] * xVec[0] + xVec[1] * xVec[1] + xVec[2] * xVec[2] )
	if fLen < 1.0e-12:
		return( ( 0.0, 0.0, 1.0 ) )
	return( ( xVec[0] / fLen, xVec[1] / fLen, xVec[2] / fLen ) )


def _cross( xA, xB ):
	return( ( xA[1] * xB[2] - xA[2] * xB[1], xA[2] * xB[0] - xA[0] * xB[2], xA[0] * xB[1] - xA[1] * xB[0] ) )


def _sub( xA, xB ):
	return( ( xA[0] - xB[0], xA[1] - xB[1], xA[2] - xB[2] ) )


def _transform_point( xPos, axRows ):
	# Max matrices are row-vector: p' = p.x * row1 + p.y * row2 + p.z * row3 + row4
	return( ( xPos[0] * axRows[0][0] + xPos[1] * axRows[1][0] + xPos[2] * axRows[2][0] + axRows[3][0],
			  xPos[0] * axRows[0][1] + xPos[1] * axRows[1][1] + xPos[2] * axRows[2][1] + axRows[3][1],
			  xPos[0] * axRows[0][2] + xPos[1] * axRows[1][2] + xPos[2] * axRows[2][2] + axRows[3][2] ) )


def _transform_vector( xVec, axRows ):
	return( ( xVec[0] * axRows[0][0] + xVec[1] * axRows[1][0] + xVec[2] * axRows[2][0],
			  xVec[0] * axRows[0][1] + xVec[1] * axRows[1][1] + xVec[2] * axRows[2][1],
			  xVec[0] * axRows[0][2] + xVec[1] * axRows[1][2] + xVec[2] * axRows[2][2] ) )


def _determinant3( axRows ):
	return( axRows[0][0] * ( axRows[1][1] * axRows[2][2] - axRows[1][2] * axRows[2][1] )
		  - axRows[0][1] * ( axRows[1][0] * axRows[2][2] - axRows[1][2] * axRows[2][0] )
		  + axRows[0][2] * ( axRows[1][0] * axRows[2][1] - axRows[1][1] * axRows[2][0] ) )


def compute_smoothing_group_normals( axPositions, axFaces, aulSmoothGroups ):
	"""Per-corner normals from smoothing groups, as Max does when there are no explicit normals. Returns [ (n0,n1,n2) ] per face."""
	axFaceNormals = []
	xVertFaces = {}
	for nFace, xFace in enumerate( axFaces ):
		xP0 = axPositions[ xFace[0] ]
		axFaceNormals.append( _cross( _sub( axPositions[ xFace[1] ], xP0 ), _sub( axPositions[ xFace[2] ], xP0 ) ) )	# area weighted
		for nVert in xFace:
			xVertFaces.setdefault( nVert, [] ).append( nFace )

	axResult = []
	for nFace, xFace in enumerate( axFaces ):
		ulGroups = aulSmoothGroups[ nFace ]
		axCorners = []
		for nVert in xFace:
			if ulGroups == 0:
				axCorners.append( _normalise( axFaceNormals[ nFace ] ) )
				continue
			xSum = [ 0.0, 0.0, 0.0 ]
			for nOther in xVertFaces[ nVert ]:
				if ( nOther == nFace ) or ( aulSmoothGroups[ nOther ] & ulGroups ):
					xSum[0] += axFaceNormals[ nOther ][0]
					xSum[1] += axFaceNormals[ nOther ][1]
					xSum[2] += axFaceNormals[ nOther ][2]
			axCorners.append( _normalise( xSum ) )
		axResult.append( tuple( axCorners ) )
	return( axResult )


#--------------------------------------------------------------------------------- Max side

_METRES_PER_UNIT = {
	"inches": 0.0254,
	"feet": 0.3048,
	"miles": 1609.344,
	"millimeters": 0.001,
	"centimeters": 0.01,
	"meters": 1.0,
	"kilometers": 1000.0,
}


def _scene_unit_scale( xOptions ):
	fScale = float( xOptions.get( "scale", 1.0 ) )
	if xOptions.get( "units" ) == "metres":
		szType = str( rt.units.SystemType ).lstrip( "#" ).lower()
		fPerUnit = _METRES_PER_UNIT.get( szType )
		if fPerUnit is None:
			raise AtmExportError( "Don't know the system unit type '%s' - export in Max system units instead" % szType )
		fScale *= fPerUnit * float( rt.units.SystemScale )
	return( fScale )


def _prop( xObj, *aszNames ):
	"""The first of the named properties the Max object has, or None."""
	if xObj is None:
		return( None )
	for szName in aszNames:
		try:
			return( getattr( xObj, szName ) )
		except Exception:
			pass
	return( None )


def _class_name( xObj ):
	try:
		return( str( rt.classOf( xObj ) ) )
	except Exception:
		return( "" )


def _colour( xMaxColour, fAlpha=1.0 ):
	if xMaxColour is None:
		return( ( 1.0, 1.0, 1.0, fAlpha ) )
	return( ( float( xMaxColour.r ) / 255.0, float( xMaxColour.g ) / 255.0, float( xMaxColour.b ) / 255.0, fAlpha ) )


def _resolve_texture_path( szPath ):
	if not szPath:
		return( None )
	szPath = str( szPath )
	if os.path.isfile( szPath ):
		return( szPath )
	# Max's own search (project folders, external file paths)
	try:
		szFound = str( rt.mapPaths.getFullFilePath( szPath ) )
		if szFound and os.path.isfile( szFound ):
			return( szFound )
		szFound = str( rt.mapPaths.getFullFilePath( os.path.basename( szPath ) ) )
		if szFound and os.path.isfile( szFound ):
			return( szFound )
	except Exception:
		pass
	try:
		szNextToScene = os.path.join( str( rt.maxFilePath ), os.path.basename( szPath ) )
		if os.path.isfile( szNextToScene ):
			return( szNextToScene )
	except Exception:
		pass
	return( szPath )		# Reported as unreadable later


def _texmap_file( xTexmap, nDepth=0 ):
	"""The image file behind a texture map: a Bitmap, or the first bitmap inside a wrapper map (Normal Bump, Output, etc)."""
	if xTexmap is None or nDepth > 4:
		return( None )
	szFile = _prop( xTexmap, "filename", "fileName", "Filename" )
	if szFile:
		return( str( szFile ) )
	for szSub in ( "normal_map", "map", "map1", "Map1", "sourceMap", "bitmap" ):
		xSub = _prop( xTexmap, szSub )
		if xSub is not None and xSub != xTexmap:
			szFile = _texmap_file( xSub, nDepth + 1 )
			if szFile:
				return( szFile )
	return( None )


def _enabled_map( xMat, szMap, szEnable ):
	xMap = _prop( xMat, szMap )
	if xMap is None:
		return( None )
	bEnabled = _prop( xMat, szEnable )
	if bEnabled is not None and not bEnabled:
		return( None )
	return( xMap )


def _gloss_to_power( fGloss ):
	# Max glossiness 0-100 -> a D3D specular power
	return( min( 128.0, 2.0 ** ( 1.0 + max( 0.0, min( 100.0, fGloss ) ) / 10.0 ) ) )


def _material_from_max( xMat, xNode, xOptions, alWarnings ):
	"""Converts a (non-multi) Max material to an AtmMaterial. Standard and Physical materials are understood; others are guessed at."""
	xOut = AtmMaterial()
	if xMat is None:
		# No material: Max shows the wire colour, so do the same
		xOut.name = "%s wire colour" % str( xNode.name )
		xOut.diffuse = _colour( _prop( xNode, "wirecolor" ) )
		xOut.ambient = xOut.diffuse
		xOut.use_colours = True
		return( xOut )

	xOut.name = str( _prop( xMat, "name" ) or "" )
	szClass = _class_name( xMat ).lower()
	xDiffuseMap = None
	xNormalMap = None
	xSpecularMap = None
	xDiffuse = None
	fOpacity = 1.0
	bOpacityMap = False
	xEmissive = ( 0.0, 0.0, 0.0, 1.0 )
	xSpecular = ( 0.0, 0.0, 0.0, 1.0 )
	fGloss = 10.0

	if szClass == "physicalmaterial":
		xDiffuse = _colour( _prop( xMat, "base_color" ) )
		fWeight = _prop( xMat, "base_weight" )
		if fWeight is not None:
			xDiffuse = ( xDiffuse[0] * fWeight, xDiffuse[1] * fWeight, xDiffuse[2] * fWeight, 1.0 )
		xDiffuseMap = _enabled_map( xMat, "base_color_map", "base_color_map_on" )
		fTransparency = _prop( xMat, "transparency" ) or 0.0
		fOpacity = 1.0 - float( fTransparency )
		bOpacityMap = ( _enabled_map( xMat, "cutout_map", "cutout_map_on" ) is not None ) or \
					  ( _enabled_map( xMat, "transparency_map", "transparency_map_on" ) is not None )
		xBump = _enabled_map( xMat, "bump_map", "bump_map_on" )
		if xBump is not None and "normal" in _class_name( xBump ).lower():
			xNormalMap = xBump
		xSpecularMap = _enabled_map( xMat, "reflectivity_map", "reflectivity_map_on" )
		fEmission = float( _prop( xMat, "emission" ) or 0.0 )
		if fEmission > 0.0:
			xEmit = _colour( _prop( xMat, "emit_color" ) )
			xEmissive = ( xEmit[0] * fEmission, xEmit[1] * fEmission, xEmit[2] * fEmission, 1.0 )
		fReflectivity = float( _prop( xMat, "reflectivity" ) or 0.0 )
		xRefl = _colour( _prop( xMat, "refl_color" ) )
		xSpecular = ( xRefl[0] * fReflectivity, xRefl[1] * fReflectivity, xRefl[2] * fReflectivity, 1.0 )
		fRoughness = float( _prop( xMat, "roughness" ) or 0.0 )
		if _prop( xMat, "roughness_inv" ):
			fRoughness = 1.0 - fRoughness
		fGloss = ( 1.0 - fRoughness ) * 100.0
	else:
		# Standard material (and a best guess for anything else with similar property names)
		xDiffuse = _colour( _prop( xMat, "diffuse", "diffuseColor", "base_color", "Diffuse_Color" ) )
		xDiffuseMap = _enabled_map( xMat, "diffuseMap", "diffuseMapEnable" )
		if xDiffuseMap is None:
			xDiffuseMap = _prop( xMat, "base_color_map", "diffuse_map", "Diffuse_Map" )
		fOpacityPercent = _prop( xMat, "opacity" )
		if fOpacityPercent is not None:
			fOpacity = float( fOpacityPercent ) / 100.0
		bOpacityMap = _enabled_map( xMat, "opacityMap", "opacityMapEnable" ) is not None
		xBump = _enabled_map( xMat, "bumpMap", "bumpMapEnable" )
		if xBump is not None and "normal" in _class_name( xBump ).lower():
			xNormalMap = xBump
		xSpecularMap = _enabled_map( xMat, "specularLevelMap", "specularLevelMapEnable" ) or \
					   _enabled_map( xMat, "specularMap", "specularMapEnable" )
		if _prop( xMat, "twoSided" ):
			xOut.double_sided = True
		fLevel = float( _prop( xMat, "specularLevel" ) or 0.0 ) / 100.0
		xSpec = _colour( _prop( xMat, "specular" ) )
		xSpecular = ( xSpec[0] * fLevel, xSpec[1] * fLevel, xSpec[2] * fLevel, 1.0 )
		fGloss = float( _prop( xMat, "glossiness" ) or 10.0 )
		if _prop( xMat, "useSelfIllumColor" ):
			xEmissive = _colour( _prop( xMat, "selfIllumColor" ) )
		else:
			fSelfIllum = float( _prop( xMat, "selfIllumAmount" ) or 0.0 ) / 100.0
			if fSelfIllum > 0.0:
				xEmissive = ( xDiffuse[0] * fSelfIllum, xDiffuse[1] * fSelfIllum, xDiffuse[2] * fSelfIllum, 1.0 )
		if szClass not in ( "standardmaterial", "standard" ):
			alWarnings.append( "Material '%s' is a %s - only Standard and Physical materials are fully understood; check it in ModelConverter" % ( xOut.name, _class_name( xMat ) ) )

	# Textures
	for nChan, xMap in ( ( TEX_DIFFUSE, xDiffuseMap ), ( TEX_NORMAL, xNormalMap ), ( TEX_SPECULAR, xSpecularMap ) ):
		szFile = _resolve_texture_path( _texmap_file( xMap ) )
		if not szFile:
			if xMap is not None:
				alWarnings.append( "Material '%s': couldn't find the image file of its %s map (%s)" % ( xOut.name, ( "diffuse", "normal", "specular" )[ nChan ], _class_name( xMap ) ) )
			continue
		if os.path.splitext( szFile )[1].lower() not in SUPPORTED_TEXTURE_EXTENSIONS:
			alWarnings.append( "Material '%s': '%s' isn't a format the game can load (use png, jpg, tga, dds or bmp) - not embedded" % ( xOut.name, os.path.basename( szFile ) ) )
			continue
		xOut.textures[ nChan ] = szFile

	fOpacity = max( 0.0, min( 1.0, fOpacity ) )
	bTextured = xOut.textures[ TEX_DIFFUSE ] is not None
	# An opacity map is usually a cut-out (leaves, fences): plain alpha blend, which also alpha-tests at 128.
	# A see-through material (glass) has no cut-off, or anything under 50% would vanish
	if bOpacityMap:
		xOut.blend_type = BLEND_ALPHA
	elif fOpacity < 0.999:
		xOut.blend_type = BLEND_ALPHA_NO_CUTOFF
	bEmissive = ( xEmissive[0] + xEmissive[1] + xEmissive[2] ) > 0.001

	# With a diffuse map Max ignores the diffuse colour, and the engine multiplies the texture by it, so use white
	xBase = ( 1.0, 1.0, 1.0 ) if bTextured else xDiffuse[ :3 ]
	xOut.diffuse = ( xBase[0], xBase[1], xBase[2], fOpacity )
	xOut.ambient = ( xBase[0], xBase[1], xBase[2], 1.0 )
	xOut.specular = xSpecular
	xOut.emissive = xEmissive
	xOut.specular_power = _gloss_to_power( fGloss )
	xOut.use_colours = ( not bTextured ) or ( xOut.blend_type != BLEND_NONE ) or bEmissive or xOptions.get( "always_use_colours", False )
	return( xOut )


def _submaterial( xMat, nMatID ):
	"""The material Max uses for faces with the given material ID."""
	nDepth = 0
	while xMat is not None and _class_name( xMat ).lower() == "multimaterial" and nDepth < 8:
		anIDs = [ int( nID ) for nID in list( _prop( xMat, "materialIDList" ) or [] ) ]
		axSubs = list( _prop( xMat, "materialList" ) or [] )
		if not axSubs:
			return( None )
		if nMatID in anIDs:
			xMat = axSubs[ anIDs.index( nMatID ) ]
		else:
			xMat = axSubs[ ( nMatID - 1 ) % len( axSubs ) ]
		nDepth += 1
	return( xMat )


def _material_key( xMat, xNode ):
	if xMat is None:
		xWire = _prop( xNode, "wirecolor" )
		return( ( "wire", int( xWire.r ), int( xWire.g ), int( xWire.b ) ) if xWire is not None else ( "wire", ) )
	try:
		return( ( "mat", int( rt.getHandleByAnim( xMat ) ) ) )
	except Exception:
		return( ( "mat", id( xMat ), str( _prop( xMat, "name" ) ) ) )


def _matrix_rows( xMatrix ):
	return( [ ( float( xRow.x ), float( xRow.y ), float( xRow.z ) ) for xRow in ( xMatrix.row1, xMatrix.row2, xMatrix.row3, xMatrix.row4 ) ] )


def _is_exportable( xNode ):
	try:
		if str( rt.superClassOf( xNode ) ) != "GeometryClass":
			return( False )
		if _class_name( xNode ) in ( "BoneGeometry", "Biped_Object", "CATBone", "HubObject", "Targetobject", "ParticleGroup", "PF_Source" ):
			return( False )
		return( bool( rt.canConvertTo( xNode, rt.TriMeshGeometry ) ) )
	except Exception:
		return( False )


def _add_node_to_builder( xBuilder, xNode, xOptions, fScale, axReferenceInverse, alWarnings ):
	xTriMesh = rt.snapshotAsMesh( xNode )		# World space, modifiers applied
	try:
		nNumVerts = int( rt.getNumVerts( xTriMesh ) )
		nNumFaces = int( rt.getNumFaces( xTriMesh ) )
		if nNumFaces == 0:
			alWarnings.append( "'%s' has no faces - skipped" % str( xNode.name ) )
			return

		axPositions = []
		for nVert in range( 1, nNumVerts + 1 ):
			xVert = rt.getVert( xTriMesh, nVert )
			axPositions.append( ( float( xVert.x ), float( xVert.y ), float( xVert.z ) ) )

		axFaces = []
		anMatIDs = []
		aulGroups = []
		for nFace in range( 1, nNumFaces + 1 ):
			xFace = rt.getFace( xTriMesh, nFace )
			axFaces.append( ( int( xFace.x ) - 1, int( xFace.y ) - 1, int( xFace.z ) - 1 ) )
			anMatIDs.append( int( rt.getFaceMatID( xTriMesh, nFace ) ) )
			aulGroups.append( int( rt.getFaceSmoothGroup( xTriMesh, nFace ) ) & 0xFFFFFFFF )

		# Corner normals: Max's own render normals (smoothing groups and any Edit Normals), or worked out from the smoothing groups
		axCornerNormals = None
		try:
			axCornerNormals = []
			for nFace in range( 1, nNumFaces + 1 ):
				axNormals = list( rt.meshop.getFaceRNormals( xTriMesh, nFace ) )
				axCornerNormals.append( tuple( ( float( xN.x ), float( xN.y ), float( xN.z ) ) for xN in axNormals ) )
				if len( axCornerNormals[-1] ) != 3:
					raise AtmExportError( "unexpected normal count" )
		except Exception:
			axCornerNormals = compute_smoothing_group_normals( axPositions, axFaces, aulGroups )

		# UVs (map channel 1)
		axUVVerts = None
		axUVFaces = None
		if rt.meshop.getMapSupport( xTriMesh, 1 ):
			nNumMapVerts = int( rt.meshop.getNumMapVerts( xTriMesh, 1 ) )
			axUVVerts = []
			for nVert in range( 1, nNumMapVerts + 1 ):
				xUVW = rt.meshop.getMapVert( xTriMesh, 1, nVert )
				axUVVerts.append( ( float( xUVW.x ), float( xUVW.y ) ) )
			axUVFaces = []
			for nFace in range( 1, nNumFaces + 1 ):
				xMapFace = rt.meshop.getMapFace( xTriMesh, 1, nFace )
				axUVFaces.append( ( int( xMapFace.x ) - 1, int( xMapFace.y ) - 1, int( xMapFace.z ) - 1 ) )
		else:
			alWarnings.append( "'%s' has no UVs (map channel 1)" % str( xNode.name ) )

		# Vertex colours (map channel 0) and alpha (map channel -2)
		axColourChannels = {}
		if xOptions.get( "vertex_colours" ):
			for nChannel in ( 0, -2 ):
				if rt.meshop.getMapSupport( xTriMesh, nChannel ):
					nNumMapVerts = int( rt.meshop.getNumMapVerts( xTriMesh, nChannel ) )
					axVerts = []
					for nVert in range( 1, nNumMapVerts + 1 ):
						xC = rt.meshop.getMapVert( xTriMesh, nChannel, nVert )
						axVerts.append( ( float( xC.x ), float( xC.y ), float( xC.z ) ) )
					axMapFaces = []
					for nFace in range( 1, nNumFaces + 1 ):
						xMapFace = rt.meshop.getMapFace( xTriMesh, nChannel, nFace )
						axMapFaces.append( ( int( xMapFace.x ) - 1, int( xMapFace.y ) - 1, int( xMapFace.z ) - 1 ) )
					axColourChannels[ nChannel ] = ( axVerts, axMapFaces )
	finally:
		try:
			rt.free( xTriMesh )
		except Exception:
			pass

	# A mirrored object (negative scale) has its faces inside out in the snapshot; Max fixes that up when it draws it
	bFlipped = _determinant3( _matrix_rows( xNode.transform ) ) < 0.0
	bMirrorX = xOptions.get( "mirror_x", True )

	# Materials for each material ID used
	xNodeMat = _prop( xNode, "material" )
	xMatIndexForID = {}
	for nMatID in set( anMatIDs ):
		xSub = _submaterial( xNodeMat, nMatID )
		xMatIndexForID[ nMatID ] = xBuilder.add_material( _material_key( xSub, xNode ),
														  lambda xSub=xSub: _material_from_max( xSub, xNode, xOptions, alWarnings ) )

	def _to_atm_pos( xPos ):
		if axReferenceInverse is not None:
			xPos = _transform_point( xPos, axReferenceInverse )
		xPos = ( xPos[0] * fScale, xPos[1] * fScale, xPos[2] * fScale )
		if bMirrorX:
			xPos = ( -xPos[0], xPos[1], xPos[2] )
		return( xPos )

	def _to_atm_normal( xNorm ):
		if axReferenceInverse is not None:
			xNorm = _transform_vector( xNorm, axReferenceInverse )
		if bFlipped:
			xNorm = ( -xNorm[0], -xNorm[1], -xNorm[2] )
		if bMirrorX:
			xNorm = ( -xNorm[0], xNorm[1], xNorm[2] )
		return( _normalise( xNorm ) )

	axAtmPositions = [ _to_atm_pos( xPos ) for xPos in axPositions ]
	for nFace, xFace in enumerate( axFaces ):
		if xFace[0] == xFace[1] or xFace[1] == xFace[2] or xFace[0] == xFace[2]:
			continue		# degenerate
		anCorners = []
		for nCorner in range( 3 ):
			nVert = xFace[ nCorner ]
			xUV = ( 0.0, 0.0 )
			if axUVFaces is not None:
				xUVMax = axUVVerts[ axUVFaces[ nFace ][ nCorner ] ]
				xUV = ( xUVMax[0], 1.0 - xUVMax[1] )		# Max has V up, D3D has it down
			ulColour = 0xFFFFFFFF
			if axColourChannels:
				fR = fG = fB = fA = 1.0
				if 0 in axColourChannels:
					axVerts, axMapFaces = axColourChannels[ 0 ]
					fR, fG, fB = axVerts[ axMapFaces[ nFace ][ nCorner ] ]
				if -2 in axColourChannels:
					axVerts, axMapFaces = axColourChannels[ -2 ]
					fA = axVerts[ axMapFaces[ nFace ][ nCorner ] ][0]
				def _byte( fVal ):
					return( max( 0, min( 255, int( round( fVal * 255.0 ) ) ) ) )
				ulColour = ( _byte( fA ) << 24 ) | ( _byte( fR ) << 16 ) | ( _byte( fG ) << 8 ) | _byte( fB )
			anCorners.append( xBuilder.add_vertex( axAtmPositions[ nVert ], _to_atm_normal( axCornerNormals[ nFace ][ nCorner ] ), xUV, ulColour ) )

		# Max faces are anticlockwise. Mirroring X turns them clockwise, which is D3D's front face, as long as we also
		# swap two corners... and the same again for a node that was already mirrored. (ModelConverter's FBX import
		# does exactly this: negate X and swap corners 1 and 2.)
		if bMirrorX != bFlipped:
			anCorners = [ anCorners[0], anCorners[2], anCorners[1] ]
		xBuilder.add_face( anCorners, xMatIndexForID[ anMatIDs[ nFace ] ] )

	if len( xBuilder.xMesh.positions ) > 0xFFFFFFFF:
		raise AtmExportError( "Too many vertices" )


_SUFFIXES = (
	( "_lod1", "medium" ),
	( "_lod2", "low" ),
	( "_collision", "collision" ),
	( "_col", "collision" ),
)


def _node_role( xNode, xOptions ):
	if not xOptions.get( "use_name_suffixes", True ):
		return( "base" )
	szName = str( xNode.name ).lower()
	for szSuffix, szRole in _SUFFIXES:
		if szName.endswith( szSuffix ):
			return( szRole )
	return( "base" )


def gather_nodes( xOptions ):
	if xOptions.get( "selected_only", True ):
		axNodes = [ xNode for xNode in rt.selection if _is_exportable( xNode ) ]
	else:
		axNodes = [ xNode for xNode in rt.objects if _is_exportable( xNode ) and not xNode.isHidden ]
	return( axNodes )


def export_atm( szFilename, xOptions=None, axNodes=None ):
	"""Exports the scene (see DEFAULT_OPTIONS) to szFilename. Returns ( summary text, [warnings] ). Raises AtmExportError."""
	if rt is None:
		raise AtmExportError( "export_atm must be run inside 3ds Max" )
	xOptions = dict( DEFAULT_OPTIONS, **( xOptions or {} ) )
	alWarnings = []

	if axNodes is None:
		axNodes = gather_nodes( xOptions )
	if not axNodes:
		raise AtmExportError( "Nothing to export - select some geometry (or untick 'Selected objects only')" )

	fScale = _scene_unit_scale( xOptions )
	xGroups = { "base": [], "medium": [], "low": [], "collision": [] }
	for xNode in axNodes:
		xGroups[ _node_role( xNode, xOptions ) ].append( xNode )
	if not xGroups[ "base" ]:
		raise AtmExportError( "Only LOD or collision objects were found (names ending _LOD1, _LOD2 or _Collision) - there's no main model" )

	axReferenceInverse = None
	if xOptions.get( "origin" ) == "pivot":
		axReferenceInverse = _matrix_rows( rt.inverse( xGroups[ "base" ][0].transform ) )

	xMeshes = {}
	bProgress = False
	try:
		rt.progressStart( "Exporting ATM" )
		bProgress = True
	except Exception:
		pass
	try:
		nDone = 0
		for szRole in ( "base", "collision", "medium", "low" ):
			if not xGroups[ szRole ]:
				continue
			xBuilder = AtmMeshBuilder()
			for xNode in xGroups[ szRole ]:
				_add_node_to_builder( xBuilder, xNode, xOptions, fScale, axReferenceInverse, alWarnings )
				nDone += 1
				if bProgress:
					rt.progressUpdate( 100.0 * nDone / len( axNodes ) )
			if xBuilder.xMesh.faces:
				xMeshes[ szRole ] = xBuilder.finish( xOptions.get( "vertex_colours", False ) )
	finally:
		if bProgress:
			rt.progressEnd()

	if "base" not in xMeshes:
		raise AtmExportError( "The objects had no faces to export" )

	abFile = build_atm_file( xMeshes[ "base" ], xOptions, xMeshes.get( "medium" ), xMeshes.get( "low" ), xMeshes.get( "collision" ), alWarnings )
	with open( szFilename, "wb" ) as pFile:
		pFile.write( abFile )

	xBase = xMeshes[ "base" ]
	szSummary = "Exported %s\n%d vertices, %d triangles, %d material(s), %d KB" % (
		os.path.basename( szFilename ), len( xBase.positions ), len( xBase.faces ), len( xBase.materials ), ( len( abFile ) + 1023 ) // 1024 )
	for szRole, szLabel in ( ( "medium", "Medium LOD" ), ( "low", "Low LOD" ), ( "collision", "Collision model" ) ):
		if szRole in xMeshes:
			szSummary += "\n%s: %d triangles" % ( szLabel, len( xMeshes[ szRole ].faces ) )
	return( szSummary, alWarnings )


#--------------------------------------------------------------------------------- Dialog

_mxDialog = None


def show_dialog():
	global _mxDialog
	try:
		from PySide6 import QtWidgets, QtCore
	except ImportError:
		from PySide2 import QtWidgets, QtCore

	xParent = None
	try:
		import qtmax
		xParent = qtmax.GetQMaxMainWindow()
	except Exception:
		pass

	class AtmExportDialog( QtWidgets.QDialog ):
		def __init__( self, xParentWidget ):
			super( AtmExportDialog, self ).__init__( xParentWidget )
			self.setWindowTitle( "ATM Export v%s" % EXPORTER_VERSION )
			self.xSettings = QtCore.QSettings( "Antiquated", "MaxATMExporter" )
			xLayout = QtWidgets.QVBoxLayout( self )
			xForm = QtWidgets.QFormLayout()
			xLayout.addLayout( xForm )

			xFileRow = QtWidgets.QHBoxLayout()
			self.xFile = QtWidgets.QLineEdit()
			xBrowse = QtWidgets.QPushButton( "..." )
			xBrowse.setFixedWidth( 30 )
			xBrowse.clicked.connect( self.OnBrowse )
			xFileRow.addWidget( self.xFile )
			xFileRow.addWidget( xBrowse )
			xForm.addRow( "File", xFileRow )

			self.xSelectedOnly = QtWidgets.QCheckBox( "Selected objects only (otherwise all visible geometry)" )
			xForm.addRow( "", self.xSelectedOnly )

			self.xUnits = QtWidgets.QComboBox()
			self.xUnits.addItems( [ "Metres (converted from the scene's system units)", "Max system units, unconverted" ] )
			xForm.addRow( "Units", self.xUnits )

			self.xScale = QtWidgets.QDoubleSpinBox()
			self.xScale.setDecimals( 5 )
			self.xScale.setRange( 0.00001, 100000.0 )
			xForm.addRow( "Extra scale", self.xScale )

			self.xOrigin = QtWidgets.QComboBox()
			self.xOrigin.addItems( [ "World origin", "Pivot of the first object" ] )
			xForm.addRow( "Model origin", self.xOrigin )

			self.xAxes = QtWidgets.QComboBox()
			self.xAxes.addItems( [ "Mirror X, as ModelConverter's FBX import (recommended)", "Unchanged, as the old .3ds import" ] )
			xForm.addRow( "Axes", self.xAxes )

			self.xEmbed = QtWidgets.QCheckBox( "Embed textures in the model" )
			self.xColours = QtWidgets.QCheckBox( "Export vertex colours" )
			self.xCompress = QtWidgets.QCheckBox( "Compress (zlib)" )
			self.xAlwaysColours = QtWidgets.QCheckBox( "Use material colours on textured materials too" )
			self.xSuffixes = QtWidgets.QCheckBox( "Objects named ..._LOD1, ..._LOD2, ..._Collision are sub-models" )
			for xCheck in ( self.xEmbed, self.xColours, self.xCompress, self.xAlwaysColours, self.xSuffixes ):
				xForm.addRow( "", xCheck )

			self.xLODMedium = QtWidgets.QDoubleSpinBox()
			self.xLODMedium.setRange( 0.0, 1.0e7 )
			self.xLODLow = QtWidgets.QDoubleSpinBox()
			self.xLODLow.setRange( 0.0, 1.0e7 )
			xForm.addRow( "LOD1 from distance", self.xLODMedium )
			xForm.addRow( "LOD2 from distance", self.xLODLow )

			self.xCreator = QtWidgets.QLineEdit()
			self.xCreator.setMaxLength( MAX_CREATOR_INFO_LEN )
			xForm.addRow( "Creator info", self.xCreator )

			xButtons = QtWidgets.QDialogButtonBox()
			xRoles = getattr( QtWidgets.QDialogButtonBox, "ButtonRole", QtWidgets.QDialogButtonBox )
			xExport = xButtons.addButton( "Export", xRoles.AcceptRole )
			xButtons.addButton( "Close", xRoles.RejectRole )
			xExport.clicked.connect( self.OnExport )
			xButtons.rejected.connect( self.close )
			xLayout.addWidget( xButtons )

			self.LoadSettings()

		def _setting( self, szKey, xDefault ):
			xValue = self.xSettings.value( szKey, xDefault )
			if isinstance( xDefault, bool ):
				return( str( xValue ).lower() in ( "true", "1" ) )
			if isinstance( xDefault, float ):
				try:
					return( float( xValue ) )
				except ( TypeError, ValueError ):
					return( xDefault )
			return( str( xValue ) if xValue is not None else xDefault )

		def LoadSettings( self ):
			xDef = DEFAULT_OPTIONS
			szFile = self._setting( "file", "" )
			if not szFile:
				try:
					szScene = os.path.splitext( str( rt.maxFileName ) )[0] or "model"
					szFile = os.path.join( str( rt.maxFilePath ) or os.path.expanduser( "~" ), szScene + ".atm" )
				except Exception:
					szFile = "model.atm"
			self.xFile.setText( szFile )
			self.xSelectedOnly.setChecked( self._setting( "selected_only", xDef[ "selected_only" ] ) )
			self.xUnits.setCurrentIndex( 0 if self._setting( "units", xDef[ "units" ] ) == "metres" else 1 )
			self.xScale.setValue( self._setting( "scale", xDef[ "scale" ] ) )
			self.xOrigin.setCurrentIndex( 1 if self._setting( "origin", xDef[ "origin" ] ) == "pivot" else 0 )
			self.xAxes.setCurrentIndex( 0 if self._setting( "mirror_x", xDef[ "mirror_x" ] ) else 1 )
			self.xEmbed.setChecked( self._setting( "embed_textures", xDef[ "embed_textures" ] ) )
			self.xColours.setChecked( self._setting( "vertex_colours", xDef[ "vertex_colours" ] ) )
			self.xCompress.setChecked( self._setting( "compress", xDef[ "compress" ] ) )
			self.xAlwaysColours.setChecked( self._setting( "always_use_colours", xDef[ "always_use_colours" ] ) )
			self.xSuffixes.setChecked( self._setting( "use_name_suffixes", xDef[ "use_name_suffixes" ] ) )
			self.xLODMedium.setValue( self._setting( "lod_medium_distance", xDef[ "lod_medium_distance" ] ) )
			self.xLODLow.setValue( self._setting( "lod_low_distance", xDef[ "lod_low_distance" ] ) )
			self.xCreator.setText( self._setting( "creator_info", xDef[ "creator_info" ] ) )

		def GetOptions( self ):
			return( {
				"selected_only": self.xSelectedOnly.isChecked(),
				"units": "metres" if self.xUnits.currentIndex() == 0 else "system",
				"scale": self.xScale.value(),
				"origin": "pivot" if self.xOrigin.currentIndex() == 1 else "world",
				"mirror_x": self.xAxes.currentIndex() == 0,
				"embed_textures": self.xEmbed.isChecked(),
				"vertex_colours": self.xColours.isChecked(),
				"compress": self.xCompress.isChecked(),
				"always_use_colours": self.xAlwaysColours.isChecked(),
				"use_name_suffixes": self.xSuffixes.isChecked(),
				"lod_medium_distance": self.xLODMedium.value(),
				"lod_low_distance": self.xLODLow.value(),
				"creator_info": self.xCreator.text(),
			} )

		def SaveSettings( self ):
			self.xSettings.setValue( "file", self.xFile.text() )
			for szKey, xValue in self.GetOptions().items():
				self.xSettings.setValue( szKey, xValue )

		def OnBrowse( self ):
			szFile, _ = QtWidgets.QFileDialog.getSaveFileName( self, "Export ATM", self.xFile.text(), "ATM models (*.atm)" )
			if szFile:
				self.xFile.setText( szFile )

		def OnExport( self ):
			szFile = self.xFile.text().strip()
			if not szFile:
				QtWidgets.QMessageBox.warning( self, "ATM Export", "Choose a file to export to" )
				return
			if not szFile.lower().endswith( ".atm" ):
				szFile += ".atm"
				self.xFile.setText( szFile )
			self.SaveSettings()
			try:
				szSummary, alWarnings = export_atm( szFile, self.GetOptions() )
			except AtmExportError as xError:
				QtWidgets.QMessageBox.critical( self, "ATM Export", str( xError ) )
				return
			except Exception as xError:
				import traceback
				traceback.print_exc()
				QtWidgets.QMessageBox.critical( self, "ATM Export", "Export failed:\n%s\n\n(Details in the MAXScript Listener)" % xError )
				return
			if alWarnings:
				for szWarning in alWarnings:
					print( "ATM Export warning: " + szWarning )
				szSummary += "\n\nWarnings:\n- " + "\n- ".join( alWarnings[ :15 ] )
				if len( alWarnings ) > 15:
					szSummary += "\n(and %d more in the MAXScript Listener)" % ( len( alWarnings ) - 15 )
			QtWidgets.QMessageBox.information( self, "ATM Export", szSummary )

	if _mxDialog is not None:
		try:
			_mxDialog.close()
		except Exception:
			pass
	_mxDialog = AtmExportDialog( xParent )
	_mxDialog.show()
	return( _mxDialog )


if __name__ == "__main__" and rt is not None:
	show_dialog()
