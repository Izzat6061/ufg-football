#version 150

#pragma optimize(on)

uniform sampler2D map_accumulation; // 0
uniform sampler2D map_modifier;     // 1
uniform sampler2D map_depth;        // 2

uniform float contextWidth;
uniform float contextHeight;
uniform float contextX;
uniform float contextY;

uniform vec2 cameraClip;

uniform float fogScale;

out vec4 stdout;

// http://mouaif.wordpress.com/2009/01/05/photoshop-math-with-glsl-shaders/

#define GammaCorrection(color, gamma) pow(color, 1.0 / gamma)

// For all settings: 1.0 = 100% 0.5=50% 1.5 = 150%
vec3 ContrastSaturationBrightness(vec3 color, float brt, float con, float sat) {
  const vec3 LumCoeff = vec3(0.2125, 0.7154, 0.0721);
  // Increase or decrease these values to adjust r, g and b color channels seperately
  vec3 AvgLumin = vec3(0.5, 0.5, 0.5);
  vec3 brtColor = color * brt;
  vec3 intensity = vec3(dot(brtColor, LumCoeff));
  vec3 satColor = mix(intensity, brtColor, sat);
  vec3 conColor = mix(AvgLumin, satColor, con);

  return conColor;
}

vec3 AlternateContrast(vec3 color, float bias) {
  return color * (1.0f - bias) + (-cos(clamp(color, 0.0f, 1.0f) * 3.14159265f) * 0.5f + 0.5f) * bias;
}

vec3 Compress(vec3 color, float startThreshold, float endThreshold) {
  float range = endThreshold - startThreshold;
  float compressedRange = 1.0f - startThreshold;
  for (int c = 0; c < 3; c++) {
    if (color[c] > startThreshold) {
      color[c] = (color[c] - startThreshold) / range; // 0 to 1
      color[c] = pow(color[c], 0.5f);
      color[c] = startThreshold + color[c] * compressedRange;
    }
  }
  return color;
}


void main(void) {
  vec2 texCoord = gl_FragCoord.xy;
  texCoord.x -= contextX;
  texCoord.y -= contextY;
  texCoord.x /= contextWidth;
  texCoord.y /= contextHeight;

  // Keep color channels aligned to avoid red/cyan ghosting on high-contrast edges.
  vec4 accum = texture2D(map_accumulation, texCoord);
  accum.a = 1.0;

  vec3 base = accum.rgb;

  ivec2 modifierSize = textureSize(map_modifier, 0);
  ivec2 modifierPixel = clamp(ivec2(texCoord * vec2(modifierSize)), ivec2(0), modifierSize - 1);
  // Keep the edge mask point-sampled while the AO box uses hardware bilinear filtering.
  vec4 modifier = texelFetch(map_modifier, modifierPixel, 0);

  // edge blur
  if (modifier.r > 0.0) {
    vec2 sourceTexel = 1.0 / vec2(textureSize(map_accumulation, 0));
    vec3 smoothPixel = vec3(0);
    smoothPixel += texture2D(map_accumulation, texCoord + vec2(0, sourceTexel.y)).xyz;
    smoothPixel += texture2D(map_accumulation, texCoord + vec2(sourceTexel.x, 0)).xyz;
    smoothPixel += texture2D(map_accumulation, texCoord + vec2(0, -sourceTexel.y)).xyz;
    smoothPixel += texture2D(map_accumulation, texCoord + vec2(-sourceTexel.x, 0)).xyz;
    smoothPixel *= 0.25;
    base = base * (1.0 - modifier.r) + smoothPixel * modifier.r;
    //base = base * (1.0 - modifier.r) + vec3(0, 0, 0) * modifier.r * 0.5 + smoothPixel * modifier.r * 0.5; // cartooney effect
    //base = base * (1.0 - modifier.r) + vec3(0, 0, 0) * modifier.r * 0.8 + smoothPixel * modifier.r * 0.2; // cartooney effect
  }


  // SSAO blur

  // The original 4x4 nearest-neighbour box, evaluated with four bilinear taps.
  // Each tap averages a disjoint 2x2 block. Explicit alignment also preserves
  // the original kernel and clamp-to-edge behaviour when upscaling 3D.
  vec2 texelSize = 1.0 / vec2(modifierSize);
  vec2 boxCenter = (floor(texCoord * vec2(modifierSize) - 1.5) + 1.0) * texelSize;
  float SSAO = texture(map_modifier, boxCenter).g;
  SSAO += texture(map_modifier, boxCenter + vec2(2.0 * texelSize.x, 0)).g;
  SSAO += texture(map_modifier, boxCenter + vec2(0, 2.0 * texelSize.y)).g;
  SSAO += texture(map_modifier, boxCenter + 2.0 * texelSize).g;
  SSAO *= 0.25;
  //SSAO = clamp(SSAO * 3.0f - 2.0f, 0.0f, 1.0f);

  //vec3 fragColor = vec3(SSAO);
  vec3 fragColor = base * SSAO;


  // fog

  float depth = texture2D(map_depth, texCoord).x;

  // convert from non-linear to linear
  float fragDepth = cameraClip.y / (depth - cameraClip.x);

//  vec3 fogColor = vec3(0.84, 0.98, 1.0);
//  vec3 fogColor = vec3(1.0, 0.9, 0.86);
//  vec3 fogColor = vec3(0.85, 0.65, 1.0);
  // PES 2018 / eFootball 26 broadcast atmosphere: crisp cool depth haze instead of milky grey
  vec3 fogColor = vec3(0.62, 0.72, 0.86);

  float fogFactor = clamp(fragDepth * 0.008f * (1.0f - fogScale) - 0.14f * fogScale, 0.0f, 0.15f);

  fragColor = fragColor * (1.0f - fogFactor) + fogColor * fogFactor;
  if (depth > 0.999f) fragColor = fogColor; // fill 'background'/sky

  float brightness = 1.06f;
  float contrastBias = 0.30f;
  float saturation = 1.18f * (0.86f + SSAO * 0.14f); // rich sunlit turf & crisp kits

  fragColor = ContrastSaturationBrightness(fragColor, brightness, 1.0f, saturation);
  fragColor = AlternateContrast(fragColor, contrastBias);

  // Subtle TV camera split tone: cool crisp shadows + slightly warm stadium floodlights
  float lum = dot(fragColor, vec3(0.2125, 0.7154, 0.0721));
  fragColor += mix(vec3(-0.012, -0.004, 0.018), vec3(0.018, 0.010, -0.006), clamp(lum, 0.0, 1.0)) * 0.65;
  fragColor = Compress(fragColor, 0.88f, 1.08f);

  // Refined broadcast lens vignette for depth focus on pitch action
  vec2 uv = texCoord * 2.0 - 1.0;
  float distSq = dot(uv, uv);
  float vignette = max(0.0, 1.0 - distSq * 0.10);
  fragColor *= vignette;
  
  // Subtle film grain (noise based on coordinates)
  float noise = fract(sin(dot(texCoord.xy ,vec2(12.9898,78.233))) * 43758.5453);
  fragColor += (noise - 0.5) / 255.0; // Zero-mean dither without darkening the pitch

  fragColor = clamp(fragColor, 0.0, 1.0);
#ifdef UFG_LINEAR_OUTPUT
  // ES linear window surfaces need the sRGB transfer that desktop GL performs
  // in hardware. No exposure boost, extra texture, light or render pass.
  vec3 encoded = 1.055 * pow(fragColor, vec3(1.0 / 2.4)) - 0.055;
  fragColor = mix(encoded, fragColor * 12.92, lessThanEqual(fragColor, vec3(0.0031308)));
#endif

  stdout = vec4(fragColor, 1.0);
}
