// galla-name: LCD grid
// LCD grid: darkens the gaps between source pixels so a handheld game looks like it is on a pixel-cell LCD (GBA style).
// Single pass, GLSL ES 1.00 compatible (RetroArch's gl driver on GLES/KMS).
#pragma parameter GRID_STRENGTH "Grid darkness" 0.40 0.0 1.0 0.05
#pragma parameter GRID_WIDTH "Grid line width (output pixels)" 1.0 0.5 3.0 0.25

#if defined(VERTEX)

attribute vec4 VertexCoord;
attribute vec4 TexCoord;
varying vec2 vTex;
uniform mat4 MVPMatrix;

void main()
{
	gl_Position = MVPMatrix * VertexCoord;
	vTex = TexCoord.xy;
}

#elif defined(FRAGMENT)

#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vTex;
uniform sampler2D Texture;
uniform vec2 TextureSize;
uniform vec2 InputSize;
uniform vec2 OutputSize;

#ifdef PARAMETER_UNIFORM
uniform float GRID_STRENGTH;
uniform float GRID_WIDTH;
#else
#define GRID_STRENGTH 0.40
#define GRID_WIDTH 1.0
#endif

void main()
{
	vec2 px = vTex * TextureSize;                 // position in source texels
	vec2 cell = floor(px);
	vec2 f = px - cell;                           // 0..1 inside the source pixel
	vec3 col = texture2D(Texture, (cell + 0.5) / TextureSize).rgb;

	// line width in source-pixel units: GRID_WIDTH output pixels
	vec2 w = max(GRID_WIDTH * InputSize / OutputSize, vec2(0.02));
	vec2 edge = min(f, 1.0 - f);                  // distance to the nearest cell edge
	vec2 lit = smoothstep(vec2(0.0), w, edge);
	float mask = lit.x * lit.y;

	col *= mix(1.0 - GRID_STRENGTH, 1.0, mask);
	col *= 1.0 + GRID_STRENGTH * 0.35;            // make up some of the brightness the lines take away
	gl_FragColor = vec4(min(col, vec3(1.0)), 1.0);
}

#endif
