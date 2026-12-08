#version 150
#include "swf_lib.shader"

#if COMPILING_VERTEX_PROGRAM

    void vert(){
        defaultvertfunc();
    }

#elif COMPILING_FRAGMENT_PROGRAM

    void frag(){
        vec4 maincolor = compute_color_full(v) * v.color_xform[0] + v.color_xform[1];
        float grey = dot(maincolor.rgb, vec3(0.299, 0.587, 0.114));
        frag_color = vec4(vec3(grey), maincolor.a);
        bias_depth();
    }

#endif
