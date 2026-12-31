// The look and the motion of a radial menu, without any Windows call.
//
// Slate pieces lie on a dark plate. The aimed piece slides out of the wheel,
// takes the accent colour and leaves its slot lit behind it; an arc on the hub
// follows the aim. Every pixel is either opaque or `outside`: the window cuts
// this colour out, which needs no compositor. Edges against the game are dark
// so that they stay clean without transparency.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace keyb {

struct TextMask {int width=0,height=0;std::vector<std::uint8_t> cover;};      // a text drawn once, 0 to 255

class Wheel {
public:
    static constexpr std::uint32_t outside=0x010203;                         // 0xRRGGBB, never drawn inside
    struct Shape {
        float half,plate,outer,inner,hub,gap,corner,slide,rim;
        explicit Shape(int size) noexcept:half(size*0.5f),plate(half*0.900f),outer(half*0.884f),inner(half*0.405f),hub(half*0.365f),
            gap(std::max(3.0f,half*0.020f)),corner(half*0.032f),slide(std::max(0.0f,std::min(half*0.080f,half-outer-3.5f))),rim(std::max(1.5f,half*0.008f)){}
        float ring() const noexcept {return inner+(outer-inner)*0.54f;}      // where the texts are centred
    };

private:
    struct Colour {
        float r,g,b;
        friend Colour operator+(Colour a,Colour o) noexcept {return {a.r+o.r,a.g+o.g,a.b+o.b};}
        friend Colour operator*(Colour a,float k) noexcept {return {a.r*k,a.g*k,a.b*k};}
    };
    static float unit(float v) noexcept {return std::clamp(v,0.0f,1.0f);}
    static Colour mix(Colour a,Colour b,float t) noexcept {t=unit(t);return a*(1-t)+b*t;}
    static Colour hex(std::uint32_t c) noexcept {return {static_cast<float>((c>>16)&255u),static_cast<float>((c>>8)&255u),static_cast<float>(c&255u)};}
    static std::uint32_t pack(Colour c) noexcept {                           // 6 at least: never the colour cut out
        const auto v=[](float x){return static_cast<std::uint32_t>(std::clamp(x,6.0f,255.0f)+0.5f);};
        return (v(c.r)<<16)|(v(c.g)<<8)|v(c.b);
    }
    static constexpr std::uint32_t plate_=0x0b0e14,rimmed=0x07080b,low=0x283142,high=0x3d4a60,core=0x131822,circle=0x3c475a,ink=0xe9eef5,dark=0x11151c;

    struct Piece {float sine=0,cosine=1,lift=0,speed=0;TextMask text,title;};
    int size_=0,aim_=0;float open_=1,arc_=0,arcSine_=0,arcCosine_=1,halfSine_=1,halfCosine_=0;
    Shape shape_{0};Colour accent_=hex(0xffb938),onAccent_=hex(dark);
    std::vector<Piece> pieces_;std::vector<std::uint8_t> sector_;std::vector<std::uint32_t> rest_;float restOpen_=-1;
    int sectorSize_=0;std::size_t sectorCount_=0;

    static float angle(float right,float up) noexcept {                      // atan2(right, up) within 0.004: far less than the gaps
        const float a=std::fabs(right),b=std::fabs(up),low_=std::min(a,b),high_=std::max(a,b),z=high_>0?low_/high_:0;
        float v=z*(0.7853982f+0.273f*(1-z));if(a>b)v=1.5707963f-v;
        if(up<0)v=3.1415927f-v;
        return right<0?-v:v;
    }
    struct Edge {float distance,up;};                                        // up: how much this edge faces the light, above
    // Distance to a piece whose axis is `p`, seen from the centre of its arcs.
    Edge edge(const Piece& p,float dx,float dy,float scale) const noexcept {
        const float r=std::sqrt(dx*dx+dy*dy)+1e-4f,out=r-shape_.outer*scale,in=shape_.inner*scale-r;
        float arc=std::max(out,in),up=(out>in?-dy:dy)/r,side=-1e6f;
        if(pieces_.size()>1){
            const float u=dx*p.cosine+dy*p.sine,v=dx*p.sine-dy*p.cosine;     // across the axis, and along it
            side=std::fabs(u)*halfCosine_-v*halfSine_+shape_.gap*0.5f*scale;
            if(side>arc){
                const float s=u<0?-1.0f:1.0f;                                // normal of this side, back in the picture
                up=-(s*halfCosine_*p.sine+halfSine_*p.cosine);
            }
        }
        const float q=shape_.corner*scale,a=arc+q,b=side+q;
        const float d=std::sqrt(std::max(a,0.0f)*std::max(a,0.0f)+std::max(b,0.0f)*std::max(b,0.0f))+std::min(std::max(a,b),0.0f)-q;
        return {d,up};
    }
    float along(float dx,float dy,float scale) const noexcept {return unit((std::sqrt(dx*dx+dy*dy)/scale-shape_.inner)/(shape_.outer-shape_.inner));}
    Colour bevel(Colour c,Edge e,float strength) const noexcept {
        const float k=unit(1+e.distance/(shape_.rim*1.6f))*strength*e.up;
        return k>0?mix(c,{255,255,255},k):mix(c,{0,0,0},-k);
    }
    Colour piece(float t) const noexcept {return mix(hex(low),hex(high),t);}
    float scale() const noexcept {const float left=1-open_;return 1-0.16f*left*left;}

    float fade() const noexcept {return 0.35f+0.65f*open_;}                  // the names can be read from the first image
    void still(float scale){                                                 // the wheel with every piece at rest, and its texts
        rest_.resize(static_cast<std::size_t>(size_)*static_cast<std::size_t>(size_));
        const float c=shape_.half,limit=shape_.plate*scale;std::size_t at=0;
        for(int y=0;y<size_;++y)for(int x=0;x<size_;++x,++at){
            const float dx=x+0.5f-c,dy=y+0.5f-c,rr=dx*dx+dy*dy;
            if(rr>limit*limit){rest_[at]=outside;continue;}
            Colour v=mix(hex(plate_),hex(rimmed),std::sqrt(rr)-limit+2);
            if(!pieces_.empty()&&rr>(shape_.inner*scale-2)*(shape_.inner*scale-2)){
                const Edge e=edge(pieces_[sector_[at]],dx,dy,scale);
                if(e.distance<0.5f)v=mix(v,bevel(piece(along(dx,dy,scale)),e,0.30f),0.5f-e.distance);
            }
            rest_[at]=pack(v);
        }
        for(const Piece& p:pieces_)write(p.text,shape_.ring()*scale*p.sine,-shape_.ring()*scale*p.cosine,hex(ink),fade(),rest_.data());
    }
    struct Area {int left,top,right,bottom;};
    Area area(const Piece& p,float shift,float margin,float scale) const noexcept {   // the pixels a piece can touch
        float l=1e6f,t=1e6f,r=-1e6f,b=-1e6f;
        const auto add=[&](float x,float y){l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);};
        for(int i=-8;i<=8;++i){                                              // along both arcs
            const float a=std::atan2(halfSine_,halfCosine_)*static_cast<float>(i)/8,s=p.sine*std::cos(a)+p.cosine*std::sin(a),c=p.cosine*std::cos(a)-p.sine*std::sin(a);
            for(const float ray:{shape_.inner*scale,shape_.outer*scale})add(ray*s+shift*p.sine,-ray*c-shift*p.cosine);
        }
        margin+=shape_.outer*0.03f;const float c=shape_.half;                // the arcs bulge a little between two points
        const auto in=[&](float v){return std::clamp(static_cast<int>(v),0,size_);};
        return {in(c+l-margin),in(c+t-margin),in(c+r+margin+1),in(c+b+margin+1)};
    }
    template<class Paint> void each(Area a,std::uint32_t* pixels,Paint paint) const {
        for(int y=a.top;y<a.bottom;++y)for(int x=a.left;x<a.right;++x)
            paint(pixels[static_cast<std::size_t>(y)*static_cast<std::size_t>(size_)+static_cast<std::size_t>(x)],x+0.5f-shape_.half,y+0.5f-shape_.half);
    }
    // The colour changes early and fast: half way between slate and accent is dull.
    static float tint(const Piece& p) noexcept {const float k=unit((p.lift-0.12f)/0.45f);return k*k*(3-2*k);}
    void slot(const Piece& p,std::uint32_t* pixels,float scale) const {      // what a piece leaves behind when it slides out
        const Colour lit=mix(hex(plate_),accent_,0.34f*unit(p.lift)),deep=mix(hex(plate_),accent_,0.10f*unit(p.lift));
        each(area(p,0,2,scale),pixels,[&](std::uint32_t& pixel,float dx,float dy){
            if(pixel==outside)return;
            const Edge e=edge(p,dx,dy,scale);if(e.distance>=0.5f)return;
            pixel=pack(mix(hex(plate_),mix(lit,deep,unit(-e.distance/(shape_.half*0.05f))),0.5f-e.distance));
        });
    }
    void lifted(const Piece& p,std::uint32_t* pixels,float scale) const {
        const float t=unit(p.lift),tone=tint(p),shift=p.lift*shape_.slide*scale,soft=shape_.half*0.055f,rim=shape_.rim*1.5f*t+0.5f,drop=soft*0.30f;
        const Colour top=mix(accent_,{255,255,255},0.18f),bottom=mix(accent_,{0,0,0},0.10f);
        each(area(p,shift,soft+drop+2,scale),pixels,[&](std::uint32_t& pixel,float dx,float dy){
            const float x=dx-shift*p.sine,y=dy+shift*p.cosine;const Edge e=edge(p,x,y,scale);
            Colour v=hex(rimmed);
            if(pixel!=outside){                                              // shadow on the plate and on the neighbours
                const float shade=1-unit((edge(p,x,y-drop,scale).distance)/soft);
                v=mix(hex(pixel),{0,0,0},0.62f*t*shade*shade);
            }else if(e.distance>rim)return;
            v=mix(v,hex(rimmed),(rim+0.5f-e.distance)*t);
            if(e.distance<0.5f){
                const float ray=along(x,y,scale);
                v=mix(v,bevel(mix(piece(ray),mix(bottom,top,ray),tone),e,0.30f+0.25f*t),0.5f-e.distance);
            }
            pixel=pack(v);
        });
    }
    void hub(std::uint32_t* pixels,float scale) const {
        const float ray=shape_.hub*scale,wide=std::max(2.0f,shape_.half*0.016f);const int r=static_cast<int>(ray)+2,c=size_/2;
        const Area a{std::max(0,c-r),std::max(0,c-r),std::min(size_,c+r+1),std::min(size_,c+r+1)};
        const float half=pieces_.size()>2?std::atan2(halfSine_,halfCosine_)*0.82f:0.9f,hs=std::sin(half),hc=std::cos(half);
        each(a,pixels,[&](std::uint32_t& pixel,float dx,float dy){
            const float d=std::sqrt(dx*dx+dy*dy)-ray;if(d>0.5f)return;
            Colour v=mix(hex(core),{255,255,255},0.035f*unit(0.5f-dy/(2*ray)));
            const float u=dx*arcCosine_+dy*arcSine_,along=dx*arcSine_-dy*arcCosine_;
            const float lit=arc_*unit(0.5f-(std::fabs(u)*hc-along*hs));      // inside the angle of the arc
            const float line=unit(d+wide*(0.45f+0.55f*lit)+0.5f);            // the lit part of the circle is wider
            v=mix(v,mix(hex(circle),accent_,lit),line);
            pixel=pack(mix(hex(pixel),v,0.5f-d));
        });
    }
    void write(const TextMask& m,float x,float y,Colour c,float opacity,std::uint32_t* pixels) const {
        if(m.width<1||m.height<1||opacity<=0)return;
        const float left=shape_.half+x-m.width*0.5f,top=shape_.half+y-m.height*0.5f;
        const int fx=static_cast<int>(std::floor(left)),fy=static_cast<int>(std::floor(top));const float px=left-static_cast<float>(fx),py=top-static_cast<float>(fy);
        const auto cover=[&](int i,int j){return i<0||j<0||i>=m.width||j>=m.height?0.0f:static_cast<float>(m.cover[static_cast<std::size_t>(j)*static_cast<std::size_t>(m.width)+static_cast<std::size_t>(i)]);};
        for(int j=std::max(0,-fy);j<=m.height&&fy+j<size_;++j)for(int i=std::max(0,-fx);i<=m.width&&fx+i<size_;++i){
            const float k=(cover(i,j)*(1-px)+cover(i-1,j)*px)*(1-py)+(cover(i,j-1)*(1-px)+cover(i-1,j-1)*px)*py;
            if(k<=0)continue;
            std::uint32_t& pixel=pixels[static_cast<std::size_t>(fy+j)*static_cast<std::size_t>(size_)+static_cast<std::size_t>(fx+i)];
            if(pixel!=outside)pixel=pack(mix(hex(pixel),c,k/255*opacity));
        }
    }
public:
    void colour(std::uint32_t rgb) noexcept {
        accent_=hex(rgb);onAccent_=hex(0.299f*accent_.r+0.587f*accent_.g+0.114f*accent_.b>140?dark:0xffffffu);restOpen_=-1;
    }
    // A new wheel: `texts` and `titles` hold one mask per entry (on the piece, and in the hub).
    void reset(int size,std::vector<TextMask> texts,std::vector<TextMask> titles){
        const std::size_t n=std::min<std::size_t>(texts.size(),255);
        size_=std::max(1,size);shape_=Shape(size_);pieces_.assign(n,Piece{});aim_=0;open_=0;arc_=0;restOpen_=-1;
        const float turn=6.2831853f,step=n?turn/static_cast<float>(n):turn;halfSine_=std::sin(step/2);halfCosine_=n>1?std::cos(step/2):-1;
        if(n==2)halfCosine_=0;
        for(std::size_t i=0;i<n;++i){
            Piece& p=pieces_[i];p.sine=std::sin(static_cast<float>(i)*step);p.cosine=std::cos(static_cast<float>(i)*step);
            p.text=std::move(texts[i]);if(i<titles.size())p.title=std::move(titles[i]);
        }
        if(sectorSize_==size_&&sectorCount_==n)return;                       // same wheel shape as before
        sectorSize_=size_;sectorCount_=n;sector_.assign(static_cast<std::size_t>(size_)*static_cast<std::size_t>(size_),0);
        if(n<2)return;
        std::size_t at=0;
        for(int y=0;y<size_;++y)for(int x=0;x<size_;++x,++at){
            float a=angle(x+0.5f-shape_.half,shape_.half-y-0.5f)+step/2;if(a<0)a+=turn;
            sector_[at]=static_cast<std::uint8_t>(static_cast<std::size_t>(a/step)%n);
        }
    }
    void aim(int entry) noexcept {                                           // 1 to n, 0: nothing
        aim_=entry>=1&&entry<=static_cast<int>(pieces_.size())?entry:0;
        if(aim_&&arc_<=0.01f){arcSine_=pieces_[static_cast<std::size_t>(aim_-1)].sine;arcCosine_=pieces_[static_cast<std::size_t>(aim_-1)].cosine;}
    }
    // Moves the pieces; false once everything has come to rest.
    bool advance(float seconds) noexcept {
        bool moving=false;
        for(float left=std::clamp(seconds,0.0f,0.05f);left>0;left-=0.002f){  // small steps: the spring stays stable
            const float dt=std::min(left,0.002f);
            for(std::size_t i=0;i<pieces_.size();++i){
                Piece& p=pieces_[i];const float goal=static_cast<int>(i)+1==aim_?1.0f:0.0f;
                p.speed+=((goal-p.lift)*1100.0f-p.speed*(goal>0?47.0f:66.0f))*dt;p.lift+=p.speed*dt;      // out: a slight bounce; back: none
                if(p.lift<0){p.lift=0;p.speed=0;}
            }
            open_=std::min(1.0f,open_+dt/0.11f);
            const float goal=aim_?1.0f:0.0f;arc_+=(goal-arc_)*(1-std::exp(-dt*28));
            if(aim_){
                const Piece& p=pieces_[static_cast<std::size_t>(aim_-1)];const float k=1-std::exp(-dt*30);
                float a=std::atan2(p.sine*arcCosine_-p.cosine*arcSine_,p.sine*arcSine_+p.cosine*arcCosine_)*k;      // the short way round
                const float s=arcSine_*std::cos(a)+arcCosine_*std::sin(a),c=arcCosine_*std::cos(a)-arcSine_*std::sin(a),l=std::sqrt(s*s+c*c);arcSine_=s/l;arcCosine_=c/l;
            }
        }
        for(std::size_t i=0;i<pieces_.size();++i){
            Piece& p=pieces_[i];const float goal=static_cast<int>(i)+1==aim_?1.0f:0.0f;
            if(std::fabs(p.lift-goal)<0.004f&&std::fabs(p.speed)<0.15f){p.lift=goal;p.speed=0;}else moving=true;
        }
        const float goal=aim_?1.0f:0.0f;if(std::fabs(arc_-goal)<0.01f)arc_=goal;else moving=true;
        if(aim_){
            const Piece& p=pieces_[static_cast<std::size_t>(aim_-1)];
            if(p.sine*arcSine_+p.cosine*arcCosine_>0.99999f){arcSine_=p.sine;arcCosine_=p.cosine;}else moving=true;
        }
        return moving||open_<1;
    }
    void settle() noexcept {                                                 // straight to the end, without motion
        for(std::size_t i=0;i<pieces_.size();++i){pieces_[i].lift=static_cast<int>(i)+1==aim_?1.0f:0.0f;pieces_[i].speed=0;}
        open_=1;arc_=aim_?1.0f:0.0f;
        if(aim_){arcSine_=pieces_[static_cast<std::size_t>(aim_-1)].sine;arcCosine_=pieces_[static_cast<std::size_t>(aim_-1)].cosine;}
    }
    void paint(std::uint32_t* pixels){                                       // size * size pixels, 0xRRGGBB
        const float s=scale();if(restOpen_!=open_){still(s);restOpen_=open_;}
        std::copy(rest_.begin(),rest_.end(),pixels);
        std::vector<const Piece*> out;for(const Piece& p:pieces_)if(p.lift>0)out.push_back(&p);
        std::stable_sort(out.begin(),out.end(),[](const Piece* a,const Piece* b){return a->lift<b->lift;});
        for(const Piece* p:out)slot(*p,pixels,s);
        for(const Piece* p:out){                                             // each piece with its text, the farthest out last
            lifted(*p,pixels,s);const float ring=(shape_.ring()+p->lift*shape_.slide)*s;
            write(p->text,ring*p->sine,-ring*p->cosine,mix(hex(ink),onAccent_,tint(*p)),fade(),pixels);
        }
        hub(pixels,s);
        if(aim_)write(pieces_[static_cast<std::size_t>(aim_-1)].title,0,0,hex(ink),fade(),pixels);
    }
    float lift(int entry) const noexcept {return entry>=1&&entry<=static_cast<int>(pieces_.size())?pieces_[static_cast<std::size_t>(entry-1)].lift:0;}
    const Shape& shape() const noexcept {return shape_;}
    int size() const noexcept {return size_;}
};

}  // namespace keyb
