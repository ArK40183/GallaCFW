// galla-name: DMG (Game Boy)
// Game Boy (DMG) LCD: maps the picture to the four shades of the original green screen, draws the pixel-cell gaps
// (the backplate shows through them) and the soft drop shadow the pixels cast down-right on the LCD.
// Single pass, GLSL ES 1.00 compatible (RetroArch's gl driver on GLES/KMS).
#pragma parameter PALETTE "Palette (0 DMG green, 1 pea soup, 2 Pocket grey)" 0.0 0.0 2.0 1.0
#pragma parameter QUANTIZE "Snap to 4 shades (0 = smooth)" 1.0 0.0 1.0 1.0
#pragma parameter GRID_STRENGTH "Pixel gap strength" 0.30 0.0 1.0 0.05
#pragma parameter GRID_WIDTH "Pixel gap width (output pixels)" 1.0 0.5 3.0 0.25
#pragma parameter SHADOW "Pixel shadow strength" 0.25 0.0 1.0 0.05
#pragma parameter SHADOW_OFFSET "Pixel shadow offset (source pixels)" 0.30 0.0 0.6 0.05
#pragma parameter BRIGHTNESS "Brightness" 1.00 0.6 1.4 0.05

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
uniform float PALETTE;
uniform float QUANTIZE;
uniform float GRID_STRENGTH;
uniform float GRID_WIDTH;
uniform float SHADOW;
uniform float SHADOW_OFFSET;
uniform float BRIGHTNESS;
#else
#define PALETTE 0.0
#define QUANTIZE 1.0
#define GRID_STRENGTH 0.30
#define GRID_WIDTH 1.0
#define SHADOW 0.25
#define SHADOW_OFFSET 0.30
#define BRIGHTNESS 1.00
#endif

// Brightness 0..1 of a source texel, by its cell index (the cell centre avoids any filtering).
float lumaAt(vec2 cell)
{
	vec3 c = texture2D(Texture, (cell + 0.5) / TextureSize).rgb;
	return dot(c, vec3(0.299, 0.587, 0.114));
}

// Level 0..3 (darkest..lightest); snapped to whole shades when QUANTIZE is on.
float levelOf(float lum)
{
	float t = clamp(lum, 0.0, 1.0) * 3.0;
	return mix(t, floor(t + 0.5), QUANTIZE);
}

void main()
{
	// Palette, darkest to lightest.
	vec3 p0, p1, p2, p3;
	if (PALETTE < 0.5) {              // classic DMG green
		p0 = vec3(0.059, 0.220, 0.059);
		p1 = vec3(0.188, 0.384, 0.188);
		p2 = vec3(0.545, 0.675, 0.059);
		p3 = vec3(0.608, 0.737, 0.059);
	} else if (PALETTE < 1.5) {       // muted "pea soup" screen
		p0 = vec3(0.122, 0.122, 0.122);
		p1 = vec3(0.302, 0.325, 0.235);
		p2 = vec3(0.545, 0.584, 0.427);
		p3 = vec3(0.769, 0.812, 0.631);
	} else {                          // Game Boy Pocket greys
		p0 = vec3(0.070, 0.070, 0.070);
		p1 = vec3(0.300, 0.300, 0.290);
		p2 = vec3(0.550, 0.550, 0.520);
		p3 = vec3(0.780, 0.780, 0.740);
	}

	vec2 px = vTex * TextureSize;                 // position in source texels
	vec2 cell = floor(px);
	vec2 f = px - cell;                           // 0..1 inside the source pixel

	float lvl = levelOf(lumaAt(cell));
	vec3 col = mix(p0, p1, clamp(lvl, 0.0, 1.0));
	col = mix(col, p2, clamp(lvl - 1.0, 0.0, 1.0));
	col = mix(col, p3, clamp(lvl - 2.0, 0.0, 1.0));

	// Pixel gaps: the lighter backplate shows through, so dark pixels get pale edges.
	vec2 w = max(GRID_WIDTH * InputSize / OutputSize, vec2(0.02));
	vec2 edge = min(f, 1.0 - f);
	vec2 lit = smoothstep(vec2(0.0), w, edge);
	float gap = 1.0 - lit.x * lit.y;
	col = mix(col, p3 * 0.92, gap * GRID_STRENGTH);

	// Drop shadow: dark neighbours up and to the left darken this pixel, as on the real glass.
	float sd = 1.0 - levelOf(lumaAt(floor(px - vec2(SHADOW_OFFSET)))) / 3.0;
	float own = levelOf(lumaAt(cell)) / 3.0;      // the shadow only shows on light areas
	float inShadow = float(floor(px - vec2(SHADOW_OFFSET)) != cell);
	col *= 1.0 - SHADOW * 0.5 * sd * own * inShadow;

	gl_FragColor = vec4(clamp(col * BRIGHTNESS, 0.0, 1.0), 1.0);
}

#endif
