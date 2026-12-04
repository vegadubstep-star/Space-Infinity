#pragma once
namespace badge {
inline void draw(Graphics& g,float x,float y,float size,bool stacked=false){
 Graphics::ScopedSaveState save(g);g.addTransform(AffineTransform::scale(size/100).translated(x,y));
 static const Path ribbons[]={
 Drawable::parseSVGPath("M0 82 L12 67 H70 Q72 82 55 82 Z"),
 Drawable::parseSVGPath("M58 37 C85 38 91 67 72 74 L70 88 C113 72 106 25 63 24 Z"),
 Drawable::parseSVGPath("M26 37 L36 24 H63 C94 24 103 46 98 64 C101 45 79 37 58 37 Z"),
 Drawable::parseSVGPath("M22 96 L31 85 H52 C71 85 77 78 70 72 L78 71 C80 92 67 96 49 96 Z"),
 Drawable::parseSVGPath("M32 14 C18 19 13 37 32 43 L59 52 C82 59 84 82 68 92 C79 81 72 71 54 66 L22 56 C-13 46 -2 15 32 14 Z"),
 Drawable::parseSVGPath("M1 41 C-4 20 17 0 48 0 H91 L81 13 H40 C17 13 0 27 1 41 Z")};
 for(int i=0;i<6;i++){
 auto& p=ribbons[i];auto b=p.getBounds();bool red=i==1||i==3;
 ColourGradient m(Colour(red?0xff091c31:0xff504e50),b.getX(),0,Colour(red?0xff0a2039:0xff666468),b.getRight(),6,false);
 m.addColour(.22,Colour(red?0xff24628b:i==4?0xff3189b9:0xffb6b3b1));m.addColour(.38,Colour(red?0xff175279:0xff585559));m.addColour(i==0?.48:.75,Colour(red?0xff77d6ff:0xfffaf9f5));
 g.setColour(Colour(0x88000000));g.fillPath(p,AffineTransform::translation(.6f,1.2f));
 g.setGradientFill(m);g.fillPath(p);
 {Graphics::ScopedSaveState local(g);g.reduceClipRegion(p);Random rng(200+i);
 for(float y=b.getY();y<b.getBottom();y+=.48f){g.setColour(Colour(rng.nextBool()?0x21ffffff:0x26000000));float x=b.getX()+rng.nextFloat()*b.getWidth()*.6f;g.drawLine(x,y,x+.55f*b.getWidth(),y,.18f);}}
 g.setColour(Colour(0x88fff6ed));g.strokePath(p,PathStrokeType(.36f));}
 g.addTransform(stacked?AffineTransform::scale(.98f).translated(-77,110):AffineTransform::scale(1.56f).translated(119,30));
 static const Path letters=[](){Path p;float pos=0;
 const char* shapes[]={"M17 1 H5 C0 1 0 7 5 7 H13 C18 7 18 14 13 14 H1","M1 15 V1 H12 C19 1 19 8 12 8 H1","M1 15 L10 1 L19 15","M18 1 H8 C-1 1 -1 14 8 14 H18","M16 1 H1 V14 H16 M1 7 H15","M0 1 H17 M8.5 1 V15","M1 0 V15 M17 0 L5 7.5 L17 15"};
 for(int i:{0,1,2,3,4,0,5,2,3,6}){p.addPath(Drawable::parseSVGPath(shapes[i]),AffineTransform::translation(pos,0));pos+=26;}return p;}();
 g.setGradientFill(ColourGradient(Colour(0xffffffff),0,0,Colour(0xffbab7b4),0,16,false));g.strokePath(letters,PathStrokeType(2.35f,PathStrokeType::curved));
 g.setColour(Colour(0xff989394));g.drawLine(18,25,113,25,.55f);g.drawLine(140,25,235,25,.55f);
 g.setColour(Colour(0xff56b8ec));for(float a:{120.f,127.f})g.drawLine(a,29,a+6,21,3);
}
}
