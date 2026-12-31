// The drawing and the motion of the radial menus (src/wheel.hpp).
#include "../src/wheel.hpp"
#include <cstdio>
#include <cstdlib>

using keyb::TextMask;
using keyb::Wheel;

static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x);std::exit(1);}}while(0)

namespace {
struct Picture {
    int size;std::vector<std::uint32_t> pixels;
    explicit Picture(int s):size(s),pixels(static_cast<std::size_t>(s)*static_cast<std::size_t>(s),0xdeadbeefu){}
    std::uint32_t at(float angle,float ray) const {                          // from the centre; angle clockwise from the top
        const int x=static_cast<int>(static_cast<float>(size)*0.5f+ray*std::sin(angle)),y=static_cast<int>(static_cast<float>(size)*0.5f-ray*std::cos(angle));
        return pixels[static_cast<std::size_t>(y)*static_cast<std::size_t>(size)+static_cast<std::size_t>(x)];
    }
};
TextMask text(int w,int h){TextMask m;m.width=w;m.height=h;m.cover.assign(static_cast<std::size_t>(w)*static_cast<std::size_t>(h),255);return m;}
void prepare(Wheel& w,int size,int entries){w.reset(size,std::vector<TextMask>(static_cast<std::size_t>(entries)),std::vector<TextMask>(static_cast<std::size_t>(entries)));}
int red(std::uint32_t c){return static_cast<int>((c>>16)&255);}
int blue(std::uint32_t c){return static_cast<int>(c&255);}
constexpr float turn=6.2831853f;

void whole(){                                                                // no hole in the disc, nothing drawn in the corners
    for(const int size:{80,97,300,641})for(int n=1;n<=20;++n){
        Wheel w;prepare(w,size,n);Picture p(size);
        for(int aim=0;aim<=n;aim+=std::max(1,n/3)){
            w.aim(aim);w.settle();w.paint(p.pixels.data());
            const float c=static_cast<float>(size)*0.5f,plate=w.shape().plate;bool holes=false,corner=true;
            for(int y=0;y<size;++y)for(int x=0;x<size;++x){
                const float dx=static_cast<float>(x)+0.5f-c,dy=static_cast<float>(y)+0.5f-c,r=std::sqrt(dx*dx+dy*dy);const std::uint32_t v=p.pixels[static_cast<std::size_t>(y*size+x)];
                if(r<plate-1&&v==Wheel::outside)holes=true;
                if(r>c&&v!=Wheel::outside)corner=false;
                if(v>0xffffffu)holes=true;
            }
            CHECK(!holes);CHECK(corner);
        }
    }
}
void detached(){                                                             // the aimed piece, and only this one, leaves the disc
    for(const int n:{2,3,6,8,12,16}){
        const int size=600;Wheel w;prepare(w,size,n);Picture p(size);const Wheel::Shape s=w.shape();const float beyond=s.plate+s.slide*0.5f;
        w.aim(0);w.settle();w.paint(p.pixels.data());
        for(int k=0;k<n;++k)CHECK(p.at(static_cast<float>(k)*turn/static_cast<float>(n),beyond)==Wheel::outside);
        const std::uint32_t quiet=p.at(turn/static_cast<float>(n),s.ring());
        w.aim(2);w.settle();w.paint(p.pixels.data());
        for(int k=0;k<n;++k)CHECK((p.at(static_cast<float>(k)*turn/static_cast<float>(n),beyond)==Wheel::outside)==(k!=1));
        const std::uint32_t lit=p.at(turn/static_cast<float>(n),s.ring());
        CHECK(red(lit)>200&&blue(lit)<120);CHECK(red(quiet)<90);
        CHECK(red(p.at(turn/static_cast<float>(n),s.inner+s.slide*0.4f))<130);        // the slot it left
    }
}
void motion(){
    Wheel w;prepare(w,400,8);Picture p(400);w.aim(3);
    float before=0,highest=0;int steps=0;bool moving=true;
    while(moving&&steps<200){moving=w.advance(0.01f);highest=std::max(highest,w.lift(3));if(steps<3)CHECK(w.lift(3)>before);before=w.lift(3);w.paint(p.pixels.data());++steps;}
    CHECK(!moving);CHECK(steps>8&&steps<45);CHECK(w.lift(3)==1);CHECK(highest>1&&highest<1.12f);            // a slight bounce, under half a second
    CHECK(!w.advance(0.01f));                                                // at rest: no more drawing
    w.aim(4);w.advance(0.02f);w.aim(7);w.advance(0.02f);CHECK(w.lift(4)>0);  // aim changed on the way
    steps=0;while(w.advance(0.016f)&&steps<200)++steps;
    CHECK(steps<45);for(int k=1;k<=8;++k)CHECK(w.lift(k)==(k==7?1.0f:0.0f));
    w.aim(0);steps=0;while(w.advance(0.016f)&&steps<200)++steps;
    CHECK(steps<45);CHECK(w.lift(7)==0);
    for(const float dt:{0.0f,-1.0f,5.0f,0.0004f}){w.aim(1);w.advance(dt);CHECK(w.lift(1)>=0&&w.lift(1)<1.2f);}      // a clock which jumps
    w.settle();CHECK(w.lift(1)==1);CHECK(!w.advance(0.01f));
    w.aim(99);CHECK((w.settle(),w.lift(1))==0);w.aim(-1);w.settle();CHECK(w.lift(0)==0&&w.lift(9)==0);
}
void texts(){                                                                // drawn on the pieces, never outside the disc nor the picture
    const int size=300;Wheel w;w.reset(size,std::vector<TextMask>(6,text(60,20)),std::vector<TextMask>(6,text(90,30)));Picture p(size);
    w.aim(1);w.settle();w.paint(p.pixels.data());const Wheel::Shape s=w.shape();
    CHECK(p.at(turn/2,s.ring())==0xe9eef5u);CHECK(red(p.at(0,s.ring()+s.slide))<40);CHECK(p.at(0,0)==0xe9eef5u);       // light on slate, dark on the accent
    w.colour(0x103080);w.settle();w.paint(p.pixels.data());CHECK(red(p.at(0,s.ring()+s.slide))>240);                   // light on a dark accent
    w.reset(120,std::vector<TextMask>(4,text(400,300)),std::vector<TextMask>(1,text(500,2)));Picture q(120);
    for(int k=0;k<=4;++k){w.aim(k);for(int i=0;i<12;++i){w.advance(0.01f);w.paint(q.pixels.data());}}
    CHECK(q.pixels.front()==Wheel::outside&&q.pixels.back()==Wheel::outside);
}
void limits(){
    for(const int size:{1,2,7}){Wheel w;prepare(w,size,5);Picture p(size);w.aim(2);w.advance(0.01f);w.paint(p.pixels.data());w.settle();w.paint(p.pixels.data());CHECK(w.size()==size);}
    Wheel w;prepare(w,200,0);Picture p(200);w.aim(1);w.settle();w.paint(p.pixels.data());CHECK(p.at(0,0)!=Wheel::outside);
    prepare(w,200,300);w.aim(255);w.settle();w.paint(p.pixels.data());CHECK(w.lift(255)==1&&w.lift(256)==0);
    prepare(w,0,3);CHECK(w.size()==1);
    for(const std::uint32_t c:{0x000000u,0x010203u,0xffffffu}){                // an accent of the colour cut out leaves no hole either
        prepare(w,200,4);w.colour(c);w.aim(1);w.settle();w.paint(p.pixels.data());CHECK(p.at(0,w.shape().ring())!=Wheel::outside);
    }
}
}  // namespace

int main(){whole();detached();motion();texts();limits();std::printf("wheel: %d checks passed\n",checks);}
