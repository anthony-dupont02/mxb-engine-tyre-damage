#include "../src/moto3d.h"   // aperçu : g++ -O2 -std=c++17 apercu/apercu_moto3d.cpp [moto.txt]
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>
using namespace moto3d;
struct Img { int w,h; std::vector<float> z; std::vector<unsigned char> c; };
struct Cam { V3 pos, fwd, right, up; float f; };
Cam regarder(V3 eye, V3 cible, float fov){ Cam c; c.pos=eye; c.fwd=unitaire(cible-eye); c.right=unitaire(cross(V3{0,1,0},c.fwd)); c.up=cross(c.fwd,c.right); c.f=1.0f/std::tan(fov/2); return c; }
bool proj(const Cam& c,const Img& im,V3 p,float& sx,float& sy,float& d){ V3 r=p-c.pos; d=dot(r,c.fwd); if(d<0.05f) return false; float x=dot(r,c.right)/d*c.f, y=dot(r,c.up)/d*c.f; sx=(x*im.h/2)+im.w/2.0f; sy=im.h/2.0f-(y*im.h/2); return true; }
void fond(Img& im,const Cam& c){ for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){ float u=(x-im.w/2.0f)/(im.h/2.0f)/c.f, v=(im.h/2.0f-y)/(im.h/2.0f)/c.f; V3 dir=unitaire(c.fwd+c.right*u+c.up*v); unsigned char* p=&im.c[3*(y*im.w+x)]; im.z[y*im.w+x]=1e9f;
 if(dir.y<-0.001f){ float t=-c.pos.y/dir.y; V3 g=c.pos+dir*t; float k=0.5f+0.06f*std::sin(g.x*3)+0.04f*std::sin(g.z*2.3f); p[0]=(unsigned char)(150*k+40);p[1]=(unsigned char)(118*k+30);p[2]=(unsigned char)(88*k+20); im.z[y*im.w+x]=t*dot(dir,c.fwd);} else { float k=std::min(1.0f,dir.y*3); p[0]=(unsigned char)(200-60*k);p[1]=(unsigned char)(215-45*k);p[2]=(unsigned char)(230-10*k);} } }
void ombre(Img& im,const Cam& c,const Pose& po){ // simple dark ellipse on ground
 for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){ float u=(x-im.w/2.0f)/(im.h/2.0f)/c.f, v=(im.h/2.0f-y)/(im.h/2.0f)/c.f; V3 dir=unitaire(c.fwd+c.right*u+c.up*v); if(dir.y>=-0.001f) continue; float t=-c.pos.y/dir.y; V3 g=c.pos+dir*t; V3 o=po.monde(V3{0,0,0}); V3 hz=po.monde(V3{0,0,1})-o, lx=po.monde(V3{1,0,0})-o; V3 dd=g-o; float a=dot(dd,hz)/1.05f, b=dot(dd,lx)/0.40f; float q=a*a+b*b; if(q<1){unsigned char* p=&im.c[3*(y*im.w+x)]; float k=1-0.5f*(1-q); for(int i=0;i<3;++i)p[i]=(unsigned char)(p[i]*k);} } }
void dessiner(Img& im,const Cam& c,const Modele& m,const Pose& po,float eq[3],float alpha){
 for(int i=0;i<m.nb();++i){ const Tri& t=m.tri(i); float sx[3],sy[3],d[3]; bool ok=true; for(int k=0;k<3;++k) ok&=proj(c,im,po.monde(t.p[k]),sx[k],sy[k],d[k]); if(!ok) continue;
  V3 fn=po.normale(cross(t.p[1]-t.p[0],t.p[2]-t.p[0])); V3 ctr=po.monde((t.p[0]+t.p[1]+t.p[2])*(1.0f/3)); float Cv[3][3]; for(int k=0;k<3;++k){ V3 w=po.monde(t.p[k]); V3 v=unitaire(c.pos-w); V3 n=po.normale(t.n[k]); if(dot(n,v)<0) n=n*-1.0f; teinte(t.m,eq,n,v,Cv[k],t.ao[k],t.pal!=255?m.palette(t.pal):nullptr);}
  int x0=std::max(0,(int)std::floor(std::min({sx[0],sx[1],sx[2]}))), x1=std::min(im.w-1,(int)std::ceil(std::max({sx[0],sx[1],sx[2]}))), y0=std::max(0,(int)std::floor(std::min({sy[0],sy[1],sy[2]}))), y1=std::min(im.h-1,(int)std::ceil(std::max({sy[0],sy[1],sy[2]})));
  float A=(sx[1]-sx[0])*(sy[2]-sy[0])-(sx[2]-sx[0])*(sy[1]-sy[0]); if(std::fabs(A)<1e-6f) continue;
  for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){ float px=x+0.5f,py=y+0.5f; float w0=((sx[1]-px)*(sy[2]-py)-(sx[2]-px)*(sy[1]-py))/A, w1=((sx[2]-px)*(sy[0]-py)-(sx[0]-px)*(sy[2]-py))/A, w2=1-w0-w1; if(w0<0||w1<0||w2<0) continue; float z=1.0f/(w0/d[0]+w1/d[1]+w2/d[2]); int id=y*im.w+x; if(z>=im.z[id]) continue; im.z[id]=z; unsigned char* p=&im.c[3*id]; for(int k=0;k<3;++k){ float v=w0*Cv[0][k]+w1*Cv[1][k]+w2*Cv[2][k]; p[k]=(unsigned char)(p[k]*(1-alpha)+255*v*alpha);} } } }
void sauver(const Img& im,const char* f){ FILE* o=fopen(f,"wb"); fprintf(o,"P6 %d %d 255\n",im.w,im.h); fwrite(im.c.data(),1,im.c.size(),o); fclose(o);}
int main(int argc,char**argv){ static Modele m; if(argc>1){ V3 d{argc>2?(float)atof(argv[2]):0.f,argc>3?(float)atof(argv[3]):0.f,argc>4?(float)atof(argv[4]):0.f}; printf("charge %d\n",(int)m.charger(argv[1],d)); } printf("tris %d hauteur %.2f\n",m.nb(),m.hauteur());
 struct Sc{ V3 eye,cible; const char* f; int nbp; } sc[3]={{{-2.6f,1.7f,2.4f},{0,0.9f,0},"/tmp/m3/a.ppm",1},{{3.4f,1.1f,0.2f},{0,0.8f,0},"/tmp/m3/b.ppm",1},{{0.6f,2.0f,-7.5f},{0,0.9f,3},"/tmp/m3/c.ppm",3}};
 float eqs[3][3]={{0.02f,0.55f,0.58f},{0.45f,0.16f,0.70f},{0.55f,0.80f,0.08f}};
 for(auto& s:sc){ Img im{1920,1200}; im.z.assign(1920*1200,1e9f); im.c.assign(1920*1200*3,0); Cam c=regarder(s.eye,s.cible,0.85f); fond(im,c);
  Pose ps[3]; ps[0]=Pose{}; if(s.nbp==3){ ps[0]=Pose{-0.9f,0,0.5f,0.25f,1,0.45f}; ps[1]=Pose{1.3f,0,3.2f,0.3f,1,0.55f}; ps[2]=Pose{-0.3f,0,7.0f,0.35f,1,0.5f}; }
  for(int k=s.nbp-1;k>=0;--k) ombre(im,c,ps[k]);
  if(s.nbp==3){ Img v{1920,1200}; v.z.assign(1920*1200,1e9f); v.c.assign(1920*1200*3,0); fond(v,c); for(int k=2;k>=0;--k) ombre(v,c,ps[k]); sauver(v,"/tmp/m3/d.ppm");
   for(int k=0;k<3;++k){ float x0,y0,d0,x1,y1,d1; proj(c,im,ps[k].monde(V3{0,0,0}),x0,y0,d0); proj(c,im,ps[k].monde(V3{0,1.80f,0}),x1,y1,d1); printf("P %d %.1f %.1f %.1f\n",k,x0,y0,y0-y1);} }
  for(int k=0;k<s.nbp;++k) dessiner(im,c,m,ps[k],eqs[k],0.95f); sauver(im,s.f);} }
