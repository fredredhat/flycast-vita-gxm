#include <cstdlib>
#include <psp2/display.h>
#include <psp2/ctrl.h>
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include <algorithm>
#include <vector>
#include <string>
#include <cstdio>
namespace VitaMenu01 {
using Str=std::string;
using Pixel=uint32_t;
struct Glyph { unsigned offset; int w,h,x,y,advance; };
#include "GuiFont01.inc"
constexpr Pixel color(unsigned v) {
    return 0xff000000u | (v>>16) | (v&0xff00) | ((v&255)<<16);
}
constexpr Pixel navy=color(0x102440), orange=color(0xff6635), white=color(0xffffff),
    paper=color(0xf2f5fa), muted=color(0x516682), line=color(0xe2e9f1);
struct Canvas {
    Pixel* p;
    Pixel* at(int x,int y){return p+y*DISPLAY_STRIDE_IN_PIXELS+x;}
    void box(int x,int y,int w,int h,Pixel c){
        for(int j=0;j<h;++j) std::fill_n(at(x,y+j),w,c);
    }
    void circle(int x,int y,int r,Pixel c){
        for(int i=-r;i<=r;i++) for(int j=-r;j<=r;j++)
            if(i*i+j*j<=r*r)*at(x+i,y+j)=c;
    }
    void text(int x,int y,int end,const Str& s,int font,Pixel c){
        for(size_t i=0;i<s.size();){
            unsigned k=(unsigned char)s[i++];
            if(k>=128){
                if((k==194||k==195)&&i<s.size()&&((s[i]&192)==128))
                    k=(k-192)*64+(s[i++]&63);
                else { k='?'; while(i<s.size()&&(s[i]&192)==128) ++i; }
            }
            if(k<32||(k>126&&k<160)) k='?';
            auto &g=glyphs[font*224+k-32];
            if(x+g.advance>end)break;
            for(int j=0;j<g.h;j++) for(int a=0;a<g.w;a++){
                unsigned alpha=mask01[g.offset+j*g.w+a];
                if(!alpha)continue;
                Pixel &dst=*at(x+g.x+a,y+g.y+j);
                Pixel v=0xff000000u;
                for(unsigned b=0;b<24;b+=8)
                    v|=((((dst>>b)&255)*(255-alpha)+((c>>b)&255)*alpha+127)/255)<<b;
                dst=v;
            }
            x+=g.advance;
        }
    }
};
struct Entry {Str name,key,kind; bool dir;};
using List=std::vector<Entry>;
static Str scan(const Str& path,List& items){
    items.clear();
    int fd=sceIoDopen(path.c_str());
    if(fd<0)return "Dossier inaccessible. Vérifie le chemin puis actualise.";
    SceIoDirent e{};
    int n;
    while((n=sceIoDread(fd,&e))>0){
        Str name=e.d_name;
        if(name.empty()||name[0]=='.'||name.find('/')!=Str::npos)continue;
        Str key=name;
        for(char& a:key)if(a>='A'&&a<='Z')a+=32;
        bool dir=SCE_S_ISDIR(e.d_stat.st_mode);
        Str kind="DOSSIER";
        if(!dir){
            auto pos=key.rfind('.');
            if(pos==Str::npos)continue;
            kind=key.substr(pos+1);
            if(kind!="chd"&&kind!="gdi"&&kind!="cdi"&&kind!="cue")continue;
            for(char& a:kind)a-=32;
        }
        items.push_back({name,key,kind,dir});
    }
    sceIoDclose(fd);
    if(n<0){items.clear();return "Lecture interrompue. Actualise la liste.";}
    std::sort(items.begin(),items.end(),[](const Entry&a,const Entry&b){
        return a.dir!=b.dir?a.dir:a.key<b.key;
    });
    return items.empty()?"Aucun jeu trouvé. Ajoute un fichier GDI, CHD, CDI ou CUE.":"";
}
static Str shorten(const Str& s,size_t limit){
    if(s.size()<=limit)return s;
    size_t left=limit/2,right=s.size()-limit/2;
    while(left&&(s[left]&192)==128)--left;
    while(right<s.size()&&(s[right]&192)==128)++right;
    return s.substr(0,left)+"..."+s.substr(right);
}
constexpr int rows=6;
static void paint(Canvas cv,const List& items,int sel,const Str& path,const Str& msg){
    cv.box(0,0,960,544,paper);
    cv.box(0,0,960,72,white);
    for(int i=0;i<3;i++)for(int j=0;j<9;j++)
        cv.box(37+i*4-j/2,20+i*12+j,40-10*i,1,orange);
    cv.text(88,14,300,"Flycast",2,navy);
    cv.text(818,26,935,"VITA  /  TA-01",0,muted);
    cv.text(32,85,460,"Bibliothèque",2,navy);
    char counter[48];
    std::snprintf(counter,sizeof counter,"%d   /   %d",items.empty()?0:sel+1,(int)items.size());
    cv.text(830,100,955,counter,0,muted);
    cv.text(34,132,925,msg.empty()?shorten(path,65):msg,0,msg.empty()?muted:color(0x97390f));
    for(int j=0;j<rows;j++){
        int i=sel/rows*rows+j,y=168+j*53;
        if(i>=(int)items.size())break;
        const auto& e=items[i];
        bool active=i==sel;
        Pixel bg=active?navy:white,fg=active?white:navy,icon=active?orange:muted;
        cv.box(32,y,896,52,bg);
        if(active)cv.box(32,y,5,52,orange);
        if(e.dir){cv.box(56,y+16,10,5,icon);cv.box(56,y+19,24,17,icon);}
        else{cv.circle(68,y+26,11,icon);cv.circle(68,y+26,8,bg);cv.circle(68,y+26,3,icon);}
        cv.text(101,y+12,783,shorten(e.dir?e.name:e.name.substr(0,e.name.size()-4),51),1,fg);
        cv.text(804,y+17,900,e.kind,0,active?white:muted);
        if(active)for(int k=-6;k<=6;k++)cv.box(906-std::abs(k),y+26+k,3,2,orange);
    }
    cv.box(0,498,960,46,navy);
    cv.text(33,512,310,"Croix / Rond   Ouvrir",0,white);
    cv.text(293,512,520,"Triangle   Retour",0,white);
    cv.text(533,512,752,"Carré   Actualiser",0,white);
    cv.text(780,512,952,"L / R   Page",0,white);
}
}
std::string gxmChooseGame01(){
    using namespace VitaMenu01;
    static_assert(DISPLAY_BUFFER_COUNT>=3 && DISPLAY_WIDTH==960 && DISPLAY_HEIGHT==544 && DISPLAY_STRIDE_IN_PIXELS>=960,"GUI01 buffers");
    Graphics* gfx=Graphics::getInstance();
    if(!gfx||!gfx->_displayBuffers[1]||!gfx->_displayBuffers[2])return {};
    Str path="ux0:/data/flycast/rom",chosen;
    List items;
    std::vector<int> parents;
    int sel=0,slot=2;
    Str msg=scan(path,items);
    unsigned prev=~0u;
    bool dirty=true;
    for(;;){
        if(dirty){
            slot=3-slot;
            void* base=gfx->_displayBuffers[slot];
            paint({static_cast<Pixel*>(base)},items,sel,path,msg);
            SceDisplayFrameBuf fb{};
            fb.size=sizeof(fb);fb.base=base;fb.pitch=DISPLAY_STRIDE_IN_PIXELS;
            fb.width=960;fb.height=544;fb.pixelformat=DISPLAY_PIXEL_FORMAT;
            if(sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME)<0)return {};
            dirty=false;
        }
        sceDisplayWaitVblankStart();
        SceCtrlData pad{};
        if(sceCtrlPeekBufferPositive(0,&pad,1)<=0)continue;
        unsigned key=pad.buttons&~prev;
        prev=pad.buttons;
        if(!chosen.empty()){
            if(prev&(SCE_CTRL_CROSS|SCE_CTRL_CIRCLE))continue;
            gfx->frontBufIndex=slot;gfx->backBufIndex=0;
            return chosen;
        }
        if(!key)continue;
        dirty=true;
        if((key&SCE_CTRL_TRIANGLE)&&!parents.empty()){
            path.resize(path.rfind('/'));
            sel=parents.back();parents.pop_back();
            msg=scan(path,items);
            if(sel>=(int)items.size())sel=0;
        }else if(key&SCE_CTRL_SQUARE){
            sel=0;msg=scan(path,items);
        }else if(!items.empty()){
            msg.clear();
            int count=(int)items.size();
            if(key&SCE_CTRL_UP)sel=(sel+count-1)%count;
            else if(key&SCE_CTRL_DOWN)sel=(sel+1)%count;
            else if(key&(SCE_CTRL_LEFT|SCE_CTRL_LTRIGGER))sel=sel<rows?0:sel-rows;
            else if(key&(SCE_CTRL_RIGHT|SCE_CTRL_RTRIGGER))sel=sel+rows<count?sel+rows:count-1;
            else if(key&(SCE_CTRL_CROSS|SCE_CTRL_CIRCLE)){
                Str next=path+"/"+items[sel].name;
                if(items[sel].dir){
                    parents.push_back(sel);sel=0;path=next;msg=scan(path,items);
                }else{
                    int fd=sceIoOpen(next.c_str(),SCE_O_RDONLY,0);
                    if(fd<0)msg="Fichier inaccessible. Actualise la liste.";
                    else{sceIoClose(fd);chosen=next;msg="Chargement du jeu...";}
                }
            }
        }
    }
}
