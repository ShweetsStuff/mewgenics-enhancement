#version 150
#include "std_in.shader"

// Encounter preview pass: drains most of the battlefield's remaining color, so a preview never reads as a real fight.
uniform sampler2D framebuf;

struct vertex {
    vec4 color;
    vec4 texcoord;
};

const float SATURATION = 0.25;
const vec3 LUMA = vec3(0.299, 0.587, 0.114);


#if COMPILING_VERTEX_PROGRAM
    out vertex v;

    void vert(){
        v.color = color;
        v.texcoord = texcoord;
        gl_Position = mvp * vec4(position.xy, 0.0, 1.0);
    }

#elif COMPILING_FRAGMENT_PROGRAM
    in vertex v;
    out vec4 frag_color;

    void frag(){
        vec4 col = texture(framebuf, v.texcoord.xy);
        frag_color = vec4(mix(vec3(dot(col.rgb, LUMA)), col.rgb, SATURATION), 1);
    }

#endif
