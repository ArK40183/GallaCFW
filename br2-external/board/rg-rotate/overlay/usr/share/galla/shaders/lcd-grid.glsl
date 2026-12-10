// galla-name: LCD grid
// LCD grid: GBA-style pixel-cell LCD. Every source pixel gets a soft vertical R/G/B subpixel stripe (each channel peaks in
// its own third of the cell and falls to ~60% on the far side, so colours fringe at edges) and a gentle darkening of the
// row gaps. The mask profile was measured from a real GBA-style LCD screenshot, so the defaults reproduce it.
// Single pass, GLSL ES 1.00 compatible (RetroArch's gl driver on GLES/KMS).
#pragma parameter LCD_STRENGTH "Subpixel stripe strength" 1.0 0.0 1.5 0.05
#pragma parameter ROW_STRENGTH "Row gap darkness" 1.0 0.0 2.0 0.05
#pragma parameter BRIGHTNESS "Brightness make-up" 1.00 1.0 1.6 0.05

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
uniform float LCD_STRENGTH;
uniform float ROW_STRENGTH;
uniform float BRIGHTNESS;
#else
#define LCD_STRENGTH 1.0
#define ROW_STRENGTH 1.0
#define BRIGHTNESS 1.00
#endif

#define TAU 6.28318530718

// Measured profile: a channel is 1.0 at the centre of its stripe and MASK_MIN on the opposite side of the cell.
#define MASK_MIN 0.60
#define MASK_SHAPE 1.00
// Row gaps: brightness lost at the top/bottom edge of a source row (centre of the row is 1.0).
#define ROW_DIP 0.13
#define ROW_SHAPE 1.50

void main()
{
	vec2 px = vTex * TextureSize;                 // position in source texels
	vec2 cell = floor(px);
	vec2 f = px - cell;                           // 0..1 inside the source pixel
	vec3 col = texture2D(Texture, (cell + 0.5) / TextureSize).rgb;

	// Subpixel stripes: R, G, B centred at 1/6, 1/2, 5/6 of the cell (left to right).
	vec3 d = vec3(f.x) - vec3(1.0 / 6.0, 0.5, 5.0 / 6.0);
	vec3 shape = pow(0.5 + 0.5 * cos(TAU * d), vec3(MASK_SHAPE));
	vec3 mask = MASK_MIN + (1.0 - MASK_MIN) * shape;

	// Row gaps: dip at the cell's top/bottom edge.
	float rowd = abs(2.0 * f.y - 1.0);
	float row = 1.0 - ROW_DIP * pow(rowd, ROW_SHAPE);

	// Fade the effect out when the output is too small to resolve it (it would alias): full strength from 3 output
	// pixels per source pixel across (one per subpixel) and 2 down, gone at 1.5 across / 1 down.
	vec2 foot = InputSize / OutputSize;           // source pixels covered by one output pixel
	float res = clamp(2.0 - 3.0 * foot.x, 0.0, 1.0);
	float resy = clamp(2.0 - 2.0 * foot.y, 0.0, 1.0);

	mask = mix(vec3(MASK_MIN + (1.0 - MASK_MIN) * 0.5), mask, res);
	mask = mix(vec3(1.0), mask, clamp(LCD_STRENGTH, 0.0, 1.5));
	row = mix(1.0 - ROW_DIP * 0.5, row, resy);
	row = mix(1.0, row, ROW_STRENGTH);

	col *= mask * row * BRIGHTNESS;
	gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}

#endif
