// SPDX-License-Identifier: Apache-2.0
// Bitmap alphabet adapted from Luis Llamas' ESP32-EnterpriseD.
#include "Game.h"
#include <algorithm>
#include <math.h>
#include <new>
#include <cstdio>
#include <cstring>

namespace arcade {
constexpr uint16_t rgb(int r,int g,int b) {
    return uint16_t((r>>3)<<11 | (g>>2)<<5 | (b>>3));
}
constexpr uint16_t white=0xffff,cyan=rgb(68,238,255),pink=rgb(255,66,136),
                   gold=rgb(255,201,60),green=rgb(91,250,151),night=rgb(6,9,24);
int Game::randomInt(int limit) {
    seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
    return int(seed%unsigned(limit));
}
bool Game::begin(int w,int h) {
    if (w<160 || w>480 || h<90 || h>270) return false;
    pixels.reset(new(std::nothrow) uint16_t[240*135]);
    if (!pixels) return false;
    w_=w; h_=h; A=B=false; tx=ty=0;
    restart(true);
    render();
    return true;
}
void Game::restart(bool automatic) {
    bot=automatic; pause=over=won=tapA=tapB=false;
    carry=0; seed=589; score=tick=wait=0;
    reset();
}
void Game::finish(bool victory) {
    over=true; won=victory; wait=0;
}
void Game::update(uint32_t dt,bool a,bool b,float x,float y) {
    const bool chord=a && b && !(A && B);
    const bool downA=a && !A,downB=b && !B;
    A=a; B=b;
    tx=std::max(-1.f,std::min(1.f,x));
    ty=std::max(-1.f,std::min(1.f,y));
    if (bot && (downA || downB)) restart(false);
    else if (over && (downA || downB)) restart(downB);
    else if (chord && !over) {
        pause=!pause;
        tapA=tapB=false;
    } else if (!pause) {
        tapA|=downA; tapB|=downB;
    }
    if (!pause) {
        carry+=std::min(dt,uint32_t(200));
        while (carry>=20) {
            carry-=20;
            if (over) {
                if (bot && ++wait>=45) restart(true);
            } else {
                ++tick;
                step();
            }
            tapA=tapB=false;
        }
    }
    render();
}
void Game::dot(int x,int y,uint16_t c) {
    if (unsigned(x)<240 && unsigned(y)<135) pixels[y*240+x]=c;
}
void Game::box(int x,int y,int w,int h,uint16_t c) {
    int l=std::max(x,0),r=std::min(240,x+w);
    if (r<=l) return;
    for (int j=std::max(y,0);j<std::min(y+h,135);j++)
        std::fill(pixels.get()+j*240+l,pixels.get()+j*240+r,c);
}
void Game::line(int x,int y,int u,int v,uint16_t c) {
    int n=std::max(1,std::max(abs(u-x),abs(v-y)));
    for (int i=0;i<=n;i++) dot(x+(u-x)*i/n,y+(v-y)*i/n,c);
}
void Game::disc(int x,int y,int r,uint16_t c,bool fill) {
    for (int j=-r;j<=r;j++) for (int i=-r;i<=r;i++) {
        int d=i*i+j*j;
        if (d<=r*r && (fill || d>=(r-1)*(r-1))) dot(x+i,y+j,c);
    }
}
void Game::text(int x,int y,const char* s,uint16_t c,int size) {
    static const char keys[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-";
    static const uint16_t glyphs[]={
        075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
        027575,065656,074447,065556,074647,074644,074557,055755,072227,011157,
        055655,044447,057755,057775,075557,075744,075573,075765,074717,072222,
        055557,055552,055775,055255,055222,071247,000700
    };
    for (;*s;s++,x+=4*size) {
        const char* p=strchr(keys,*s);
        if (!p) continue;
        for (int j=0;j<5;j++) for (int i=0;i<3;i++)
            if (glyphs[p-keys] & (1<<(14-3*j-i))) box(x+i*size,y+j*size,size,size,c);
    }
}
void Game::number(int x,int y,int v,uint16_t c,int size) {
    char buf[16];
    std::snprintf(buf,sizeof(buf),"%d",v);
    text(x,y,buf,c,size);
}
void Game::stars(int scroll) {
    for (int i=1;i<=95;i++) {
        int x=(i*173+i*i*41+scroll*(1+i%3))%240;
        dot(x,13+(i*61+i*i*9)%121,i%4?rgb(39,46,87):rgb(119,139,189));
    }
}
void Game::render() {
    box(0,0,240,135,night);
    draw();
    box(0,0,240,11,rgb(9,14,31));
    box(0,10,240,1,rgb(46,62,90));
    text(5,2,"MISSILE DEFENSE",gold);
    text(98,2,bot?"DEMO  A PLAY":"PLAYER",bot?gold:white);
    text(180,2,"SCORE",white);
    number(206,2,score,gold);
    if (pause || over) {
        box(56,51,128,42,gold);
        box(57,52,126,40,night);
        const char* title=pause?"PAUSED":won?"YOU WIN":"GAME OVER";
        text(121-int(strlen(title))*4,60,title,white,2);
        const char* hint=pause?"A AND B TO RESUME":bot?"A TO PLAY":"A RETRY   B DEMO";
        text(120-int(strlen(hint))*2,78,hint,gold);
    }
}
void Game::composeRows(int y,int count,uint16_t* out,bool swap) const {
    if (!out || y<0 || y>=h_ || count<1 || count>h_-y) return;
    for (int j=y;j<y+count;j++) {
        const auto* row=pixels.get()+(j*135/h_)*240;
        for (int i=0;i<w_;i++) {
            uint16_t c=row[i*240/w_];
            *out++=swap?uint16_t((c<<8)|(c>>8)):c;
        }
    }
}

void Game::reset() {
    x=120; y=66; left=6; cool=sent=0; level=1;
    std::fill(city,city+6,true);
    for (auto& m:drops) m.age=0;
    for (auto& r:rings) r.age=0;
}
int Game::radius(int age) const { return age<=22?age:44-age; }
void Game::pulse(int u,int v) {
    for (auto& r:rings) if (!r.age) { r={u,v,1}; break; }
}
void Game::step() {
    if (cool) --cool;
    if (tick%std::max(16,43-4*level)==1 && sent<12) {
        for (auto& m:drops) if (!m.age) {
            int id=randomInt(6);
            while (!city[id]) id=(id+1)%6;
            int start=6+randomInt(228);
            m={start,12,id,1,152-level*12+randomInt(36),start};
            ++sent; break;
        }
    }
    for (auto& r:rings) if (r.age && ++r.age>=44) r.age=0;
    int count=0,target=-1;
    for (int i=0;i<14;i++) {
        auto& m=drops[i];
        if (!m.age) continue;
        ++count;
        ++m.age;
        m.x=m.origin+(20+40*m.city-m.origin)*m.age/m.duration;
        m.y=12+104*m.age/m.duration;
        for (const auto& r:rings) if (r.age) {
            int u=r.x-m.x,v=r.y-m.y,d=radius(r.age);
            if (u*u+v*v<=d*d) {
                m.age=0; score+=50; pulse(m.x,m.y); break;
            }
        }
        if (!m.age) continue;
        if (m.age>=m.duration) {
            m.age=0;
            if (city[m.city]) { city[m.city]=false; --left; }
            if (!left) { finish(); return; }
        } else if (target<0 || drops[target].y<m.y) target=i;
    }
    if (!count && sent==12) {
        if (level==5) { finish(true); return; }
        ++level; sent=0;
    }
    if (bot && target>=0) {
        x=drops[target].x; y=drops[target].y+4;
    } else {
        x=std::max(4,std::min(235,x+int(tx*5)));
        y=std::max(16,std::min(115,y+int(ty*5)));
    }
    if (!bot && tapB) {
        int i=0;
        while (i<6 && 20+40*i<=x) ++i;
        x=20+(i%6)*40; y=84;
    }
    if (!cool && (bot?(target>=0 && drops[target].y>50):(A || tapA))) {
        pulse(x,y); cool=17;
    }
}
void Game::draw() {
    for (int j=11;j<135;j++) box(0,j,240,1,rgb(5+j*j/300,7+j/12,28+j/4));
    stars(0);
    for (int i=0;i<240;i++) {
        int h=int(8+4*sinf(i*.075f)+5*cosf(i*.12f));
        box(i,122-h,1,h,rgb(34,30,70));
    }
    box(0,122,240,13,rgb(12,13,35));
    for (int k=0;k<6;k++) {
        int u=20+40*k;
        for (int j=0;j<5;j++) {
            int h=city[k]?5+(j*7+k*3)%10:2;
            box(u-12+j*5,122-h,4,h,city[k]?cyan:pink);
            if (city[k]) for (int a=2;a<h;a+=3) box(u-11+j*5,122-a,2,1,night);
        }
    }
    for (auto m:drops) if (m.age) {
        line(m.origin,12,m.x,m.y,rgb(224,70,102));
        disc(m.x,m.y,2,gold); dot(m.x,m.y,white);
    }
    for (auto r:rings) if (r.age) {
        int d=radius(r.age);
        disc(r.x,r.y,d,r.age<22?cyan:gold,false);
        disc(r.x,r.y,d/2,pink,false);
        if (d<6) disc(r.x,r.y,d,white);
    }
    line(x-4,y,x+4,y,white); line(x,y-4,x,y+4,white);
    text(4,126,"WAVE",white); number(25,126,level,cyan);
    box(88,127,64,3,rgb(40,52,80)); box(88,127,64-64*cool/17,3,gold);
    text(185,126,"CITIES",white); number(216,126,left,cyan);
}
}
