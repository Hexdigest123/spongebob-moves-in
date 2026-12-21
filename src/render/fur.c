/* The fur grows from the current drawing, including animated limbs. Work in
 * the actor's own units so that the tufts keep their size through a turn,
 * zoom or pose change. Ignore adjacent atlas cells, including at the hem. */
#include "render/civilian.h"

#include <math.h>
#include <stddef.h>

static const char *shader =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor; out vec4 finalColor;\n"
    "uniform sampler2D texture0; uniform vec4 region; uniform vec2 size;\n"
    // Style: palette, premultiplied stage flag, animated civilian lip (x,y).
    "uniform vec4 style;\n"
    "vec4 sampleAt(vec2 p,float lod){\n"
    "  vec2 uv=p/size;\n"
    "  if(any(lessThan(uv,vec2(0))) || any(greaterThan(uv,vec2(1))))return vec4(0);\n"
    "  return textureLod(texture0,region.xy+uv*region.zw,lod);\n"
    "}\n"
    "float tuft(float x){float u=fract(x);return min(u*1.35,(1.-u)*3.86);}\n"
    "void main(){\n"
    " vec2 p=(fragTexCoord-region.xy)*size/region.zw;\n"
    " vec4 c=sampleAt(p,0.); bool stage=style.y>0.;\n"
    " vec2 q=vec2(p.x-size.x*.5,p.y-(stage?120.:size.y));\n"
    " if(stage)c.rgb/=max(.001,c.a);\n"
    " float edge=0.; vec3 tint=vec3(.11,.37,.09);\n"
    " float level=1.-smoothstep(-19.,-5.,q.y);\n"
    // The opening follows the lip even on a wide fish. Keep its sharp
    // transition out of the ray length: a longer ray beyond that transition
    // could reach the head while the intervening pixels missed it.
    " bool civilian=style.x==4.; float coat=1.;\n"
    " if(civilian){\n"
    "   vec2 lip=(p-style.zw)*vec2(sign(region.z)*53./size.x,1.);\n"
    "   coat=smoothstep(.82,1.08,length((lip+vec2(5.,5.))/vec2(21.,18.)));\n"
    "   float chin=smoothstep(-15.,-4.,lip.x);\n"
    "   level=mix(smoothstep(-32.,2.,lip.y),smoothstep(5.,19.,lip.y),chin);\n"
    "   level*=smoothstep(7.,24.,p.y)*(1.-smoothstep(54.,70.,p.y));\n"
    " }\n"
    " if(c.a<.85 && level>0.){\n"
    // Measure each lock along one ray. Civilian cells have less room for
    // narrow tips: use 22 locks per turn, with a broad crest on each side.
    // Shorten the locks near the center where the rays converge.
    "   vec2 root=q+vec2(.001,43.); float a=atan(root.y,root.x);\n"
    "   float tip;\n"
    "   if(civilian){\n"
    "     float u=fract(a*3.501409+.62+.075*sin(7.*a)+.04*sin(4.*a));\n"
    "     tip=min(1.,min(u*1.90,(1.-u)*2.80));\n"
    "     level*=min(.93,length(root)/23.);\n"
    "   }else tip=tuft(a*5.252113+.19*sin(9.*a)+.08*sin(4.*a));\n"
    "   vec2 lock=root/max(length(root),.01)*(1.7+5.6*tip)*level;\n"
    "   for(int i=1;i<=8;i++){\n"
    "     float f=float(i)*.125;\n"
    "     edge=max(edge,sampleAt(p-lock*f,civilian?1.:0.).a*(1.-f*.52));\n"
    "   }\n"
    "   tint=mix(vec3(.048,.245,.09),vec3(.28,.65,.085),smoothstep(.51,.68,edge));\n"
    "   tint+=vec3(.12,.09,.015)*(tip-.45);\n"
    " }\n"
    " vec3 rgb=c.rgb;\n"
    " bool skin=civilian?c.a>0. && coat>0. && level>0.:\n"
    "           style.x==1.?rgb.r>.52 && rgb.g>.44 && rgb.b<.57*rgb.g:\n"
    "           style.x==2.?rgb.g>.30 && rgb.g>1.16*rgb.r && rgb.g>1.44*rgb.b:\n"
    "           rgb.r>.53 && rgb.g>.28 && rgb.g<.86*rgb.r && rgb.b>.78*rgb.g;\n"
    " if(skin){\n"
    // Break the scallops into individual curling locks with different
    // offsets. Leave the eyes, mouth and the bridge of the nose free.
    "   float h=q.y+1.7*sin(q.x*.24)+1.3*sin(q.x*.62+q.y*.18);\n"
    "   float u=(q.x-1.6*sin(.26*h))/9.3+floor(h/9.)*.61;\n"
    "   float a=tuft(u); float d=fract(h/9.)-.46*a;\n"
    "   float face=civilian?1.-coat:1.-smoothstep(.55,1.,length((q-vec2(3.,-49.))/vec2(19.,22.)));\n"
    "   float seam=smoothstep(.015,.10,abs(d-.28));\n"
    "   float value=dot(rgb,vec3(.31,.56,.13));\n"
    "   vec3 moss=mix(vec3(.02,.31,.095),vec3(.59,.96,.16),value);\n"
    "   float lock=a*(.20*exp(-48.*(d-.10)*(d-.10))-.51*(1.-seam));\n"
    "   moss*=1.+(1.-face)*lock;\n"
    // Keep clothing colors through the middle and tint the flanks more
    // strongly. A deeper green gives lime skin visible contrast too.
    "   float amount=.96-.11*face;\n"
    "   if(civilian){\n"
    "     float green=smoothstep(.0,.14,rgb.g-max(rgb.r,rgb.b));\n"
    "     float flank=smoothstep(.05,.31,abs(q.x)/size.x);\n"
    "     moss*=mix(vec3(1.),vec3(.60,.84,.68),green);\n"
    "     amount=mix(.16,.88,max(green,flank))*coat*level;\n"
    "     amount*=smoothstep(.21,.41,value)*(1.-smoothstep(.84,.94,value));\n"
    "   }\n"
    "   rgb=mix(rgb,moss,amount);\n"
    " } else if(style.x==3. && rgb.r>.31 && rgb.g<.36 && rgb.r>rgb.g*1.6){\n"
    "   rgb=mix(rgb,vec3(.055,.24,.085),.84);\n"
    " }\n"
    " float alpha=max(c.a,smoothstep(.25,.46,edge));\n"
    " finalColor=fragColor*vec4(mix(tint,rgb,c.a),alpha);\n"
    "}\n";

bool fur_init(Cast *cast)
{
    cast->fur = LoadShaderFromMemory(NULL,shader);
    if (!IsShaderValid(cast->fur)) return false;
    cast->fur_region = GetShaderLocation(cast->fur,"region");
    cast->fur_size = GetShaderLocation(cast->fur,"size");
    cast->fur_style = GetShaderLocation(cast->fur,"style");
    return cast->fur_region >= 0 && cast->fur_size >= 0 && cast->fur_style >= 0;
}

static void draw_fur(const Cast *cast, Vector4 style, Texture2D texture, Rectangle src, Rectangle dst,
                     Vector2 pivot, float angle, Color tint, Vector2 size)
{
    if (cast->masking) {
        DrawTexturePro(texture,src,dst,pivot,angle,tint);
        return;
    }
    Vector4 region = {(src.x-fminf(src.width,0))/texture.width,
                      (src.y-fminf(src.height,0))/texture.height,
                      src.width/texture.width,src.height/texture.height};
    // Extend only the drawing quad. The civilian crop has a 3x2 texel
    // gutter, enough for the half-resolution alpha probes along each lock.
    if (!style.y) {
        float du = 9*fabsf(src.width)/size.x, dv = 9*fabsf(src.height)/size.y;
        src.x -= du;
        src.y -= dv;
        src.width += copysignf(2*du,src.width);
        src.height += copysignf(2*dv,src.height);
        float dx = 9*dst.width/size.x, dy = 9*dst.height/size.y;
        dst.width += 2*dx;
        dst.height += 2*dy;
        pivot.x += dx;
        pivot.y += dy;
    }
    BeginShaderMode(cast->fur);
    SetShaderValue(cast->fur,cast->fur_region,&region,SHADER_UNIFORM_VEC4);
    SetShaderValue(cast->fur,cast->fur_size,&size,SHADER_UNIFORM_VEC2);
    SetShaderValue(cast->fur,cast->fur_style,&style,SHADER_UNIFORM_VEC4);
    DrawTexturePro(texture,src,dst,pivot,angle,tint);
    EndShaderMode();
}

void fur_sprite(const Cast *cast, int who, Texture2D texture, Rectangle src, Rectangle dst,
                Vector2 pivot, float angle, Color tint, Vector2 size, bool stage)
{
    Vector4 style = {who == SPONGEBOB ? 1 : who == DAVE ? 2 : 3,stage,0,0};
    draw_fur(cast,style,texture,src,dst,pivot,angle,tint,size);
}

void draw_home_fish(const Art *art, Rectangle box, const CityHome *home, bool left,
                    FishPose pose, float phase, Color tint)
{
    int look = home->look;
    if (home->wish.fur_ticks <= 0 || !art->cast || !art->cast->fur.id) {
        draw_civilian(art,box,look,left,pose,phase,tint);
        return;
    }
    Texture2D texture = art->civilians[civilian_sheet(look)];
    if (!texture.id) return;
    Rectangle src = civilian_frame(look,pose,phase);
    if (left) src.width = -src.width;
    Vector2 size = {civilian_width(look),78};
    Vector2 lip = civilian_mouth((Rectangle){0,0,size.x,size.y},look,left,pose,phase);
    draw_fur(art->cast,(Vector4){4,0,lip.x,lip.y},texture,src,box,(Vector2){0},0,tint,size);
}
