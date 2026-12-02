/* Geometry adapted from GD2, Copyright (C) 2013-2021 James Bowman. */
typedef struct { int x,y; } xy;
typedef struct { xy size,center; uint32_t source; uint16_t format; int8_t handle; } Bitmap;
static void xy_set(xy *p,int x,int y) { p->x=x;p->y=y; }
static void xy_draw(const xy *p, uint8_t offset) { eve_Vertex2f(p->x-PIXELS(offset),p->y-PIXELS(offset)); }
static void xy_rotate(xy *p,int angle) {
 int32_t s=eve_rsin(32767,angle), c=eve_rcos(32767,angle);
 int x=(p->x*c-p->y*s)>>15, y=(p->x*s+p->y*c)>>15;
 p->x=x;p->y=y;
}
static unsigned stride(unsigned f,unsigned w) {
 if(f==L1) return (w+7)/8;
 if(f==L4) return (w+1)/2;
 if(f==L8||f==PALETTED) return w;
 return w*2;
}
static void Bitmap_setup(const Bitmap *b) {
 eve_BitmapSource(b->source);
 eve_BitmapLayout(b->format,stride(b->format,b->size.x),b->size.y);
 eve_BitmapSize(NEAREST,BORDER,BORDER,b->size.x,b->size.y);
}
static void Bitmap_draw(const Bitmap *b,const xy *p,int16_t angle) {
 xy pos=*p;
 eve_BitmapHandle(b->handle==-1?15:b->handle);
 if(b->handle==-1) Bitmap_setup(b);
 eve_Begin(BITMAPS);
 if(!angle) {
  eve_BitmapSize(NEAREST,BORDER,BORDER,b->size.x,b->size.y);
  eve_Vertex2f(pos.x-16*b->center.x,pos.y-16*b->center.y);
 } else {
  xy corners[4]={{0,0},{b->size.x,0},{0,b->size.y},{b->size.x,b->size.y}};
  xy tl={32767,32767},br={-32768,-32768};
  for(int i=0;i<4;++i) {
   corners[i].x=(corners[i].x-b->center.x)*16;
   corners[i].y=(corners[i].y-b->center.y)*16;
   xy_rotate(&corners[i],angle);
   corners[i].x+=pos.x;corners[i].y+=pos.y;
   tl.x=min(tl.x,corners[i].x);tl.y=min(tl.y,corners[i].y);
   br.x=max(br.x,corners[i].x);br.y=max(br.y,corners[i].y);
  }
  eve_BitmapSize(BILINEAR,BORDER,BORDER,(br.x-tl.x+15)>>4,(br.y-tl.y+15)>>4);
  eve_SaveContext();
  eve_cmd_loadidentity();
  eve_cmd_translate((pos.x-tl.x)*4096,(pos.y-tl.y)*4096);
  eve_cmd_rotate(angle);
  eve_cmd_translate(F16(-b->center.x),F16(-b->center.y));
  eve_cmd_setmatrix();
  eve_Vertex2f(tl.x,tl.y);
  eve_RestoreContext();
 }
}
static void Bitmap_draw_xy(const Bitmap *b,int x,int y,int16_t angle) {
 xy p={x*16,y*16};Bitmap_draw(b,&p,angle);
}
typedef struct { int x0,y0,x1,y1; int x[8],y[8]; unsigned n; } Poly;
static void Poly_begin(Poly *p) {
 p->n=0;p->x0=12800;p->y0=7680;p->x1=0;p->y1=0;
 eve_ColorMask(0,0,0,0);eve_StencilOp(KEEP,INVERT);eve_StencilFunc(ALWAYS,255,255);
}
static void Poly_v(Poly *p,int x,int y) {
 p->x0=min(p->x0,x>>4);p->x1=max(p->x1,x>>4);
 p->y0=min(p->y0,y>>4);p->y1=max(p->y1,y>>4);
 if(p->n>=8) fail("Polygon vertex overflow");
 p->x[p->n]=x;p->y[p->n++]=y;
}
static void Poly_paint(Poly *p) {
 p->x0=max(0,p->x0);p->y0=max(0,p->y0);
 p->x1=min(12800,p->x1);p->y1=min(7680,p->y1);
 eve_ScissorXY(p->x0,p->y0);eve_ScissorSize(p->x1-p->x0+1,p->y1-p->y0+1);
 eve_Begin(EDGE_STRIP_B);
 for(unsigned i=0;i<p->n;++i) eve_Vertex2f(p->x[i],p->y[i]);
 eve_Vertex2f(p->x[0],p->y[0]);
}
