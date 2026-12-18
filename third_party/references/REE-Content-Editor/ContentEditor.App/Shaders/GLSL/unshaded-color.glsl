#ifdef VERTEX_PROGRAM

#include "includes/vertex_attr.glsl";

#include "includes/global.glsl";

uniform mat4 uModel;

#ifdef ENABLE_SKINNING
#include "includes/anim_headers.glsl";
#endif

out vec3 worldPos;

void main()
{
#include "includes/anim_vert.glsl";
#include "includes/instance_transform.glsl";
    vec4 wpos = transform * finalPosition;
    worldPos = wpos.xyz;
    gl_Position = uProjectionView * wpos;
}
#endif

#ifdef FRAGMENT_PROGRAM

#include "includes/global.glsl";

uniform vec4 _MainColor;
uniform float _FadeMaxDistance;
in vec3 worldPos;

layout(location = 0) out vec4 FragColor;

void main()
{
    float colorMult = 1.0;
    if (_FadeMaxDistance < 1000000) {
        colorMult = clamp(1 - length(uCameraPosition - worldPos) / _FadeMaxDistance, 0, 1);
    }
    FragColor = _MainColor * colorMult;
    if (FragColor.a <= 0) discard;
}

#endif
