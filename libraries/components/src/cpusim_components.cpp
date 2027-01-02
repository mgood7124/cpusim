#include "cpusim_components.h"
#include <algorithm>
#include <cmath>
#include <cstring>
static const CsComponentDescriptor catalog[]={
 {0,0,"Input","Sources","Toggle or pulse logic input"},
 {1,1,"Output","Sinks","Display a logic signal"},
 {2,2,"AND","Logic","High when both inputs are high"},
 {3,3,"OR","Logic","High when either input is high"},
 {4,4,"XOR","Logic","High when inputs differ"},
 {5,5,"NOT","Logic","Invert one input"},
 {6,6,"NAND","Logic","Inverted AND"},
 {7,7,"NOR","Logic","Inverted OR"},
 {8,8,"Clock","Sources","Periodic clock source"}
};
extern "C" int cs_components_count(void){return (int)(sizeof(catalog)/sizeof(catalog[0]));}
extern "C" const CsComponentDescriptor* cs_components_get(int index){return index>=0&&index<cs_components_count()?&catalog[index]:0;}
extern "C" int cs_components_layout(CsRect bounds,float item_height,float gap,CsComponentItem*items,int capacity){
 if(item_height<=0||gap<0||bounds.width<=0||bounds.height<=0)return 0;
 float preferred=132.0f;int columns=std::max(1,(int)std::floor((bounds.width+gap)/(preferred+gap)));
 float width=(bounds.width-gap*(columns-1))/columns;
 int count=cs_components_count();
 for(int i=0;i<count;i++)if(items&&i<capacity){int row=i/columns,col=i%columns;items[i]={i,{bounds.x+col*(width+gap),bounds.y+row*(item_height+gap),width,item_height}};}
 return count;
}
extern "C" int cs_components_draw(CsVectorCanvas*canvas,CsRect bounds,float item_height,float gap,int selected_id,CsColor panel,CsColor tile,CsColor selected,CsColor text_color){
 if(!canvas)return 0;cs_vector_rect(canvas,bounds,{panel,panel,0,1});
 if(!cs_vector_push_clip(canvas,bounds))return 0;
 CsComponentItem items[16];int count=cs_components_layout(bounds,item_height,gap,items,16);
 for(int i=0;i<count&&i<16;i++){
  const CsComponentDescriptor*d=cs_components_get(items[i].id);if(!d)continue;
  CsRect r=items[i].bounds;CsColor fill=d->id==selected_id?selected:tile;
  cs_vector_rect(canvas,r,{fill,{0,0,0,0},0,1});
  cs_vector_text_ellipsis(canvas,d->name,(int)std::strlen(d->name),r.x+8,r.y+item_height*.64f,std::min(16.0f,item_height*.38f),std::max(1.0f,r.width-16),text_color);
 }
 cs_vector_pop_clip(canvas);
 return count;
}
