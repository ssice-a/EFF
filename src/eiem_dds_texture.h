#pragma once
#include "eiem_native_input.h"

// DDS is an editable disk container. The native loader receives only the
// already GPU-encoded mip range; no image decoder or compressor runs here.
namespace EiemDdsTexture {
using namespace EiemNativeInput;
struct Layout {unsigned width=0,height=0,mips=0,format=0;bool linear=false,colorKnown=false;size_t offset=0,bytes=0;};
inline bool NativeBaseSupported(unsigned width,unsigned height,unsigned format){
 return format==4||(width>=4&&height>=4);
}
inline bool SupportedFormat(unsigned format){
 return format==4||format==10||format==12||format==25||format==26||format==27;
}
inline size_t BlockBytes(unsigned format){
 return (format==10||format==26)?8u:16u;
}
inline size_t MipBytes(unsigned width,unsigned height,unsigned mips,unsigned format){
 Require(width&&height&&width<=16384&&height<=16384&&mips,"DDS dimensions/mips invalid");
 unsigned maximum=1;for(auto n=std::max(width,height);n>1;n>>=1)++maximum;
 Require(mips<=maximum&&SupportedFormat(format),"DDS format/mip count unsupported (use RGBA8, BC1/DXT1, BC3/DXT5, BC4, BC5 or BC7)");
 const size_t blk=BlockBytes(format);
 size_t bytes=0;for(unsigned i=0;i<mips;++i){bytes=AddSize(bytes,format==4?MultiplySize(MultiplySize(width,height),4):MultiplySize(MultiplySize(std::max(1u,(width+3)/4),std::max(1u,(height+3)/4)),blk));width=std::max(1u,width/2);height=std::max(1u,height/2);}return bytes;
}
inline Layout Parse(const Bytes& header,size_t fileBytes){
 Require(header.size()>=128&&fileBytes>=128&&!memcmp(header.data(),"DDS ",4)&&Le(header,4,4)==124&&Le(header,76,4)==32,"DDS header invalid");
 // Photoshop writes depth=1 for ordinary 2D DDS without DDSD_DEPTH.
 auto flags=Le(header,8,4);Require((flags&0x1007)==0x1007&&!(flags&0x800000)&&!Le(header,112,4)&&Le(header,24,4)<=1,"DDS must be one ordinary 2D texture");
 Layout result;result.height=unsigned(Le(header,12,4));result.width=unsigned(Le(header,16,4));result.mips=unsigned(Le(header,28,4));if(!result.mips)result.mips=1;
 auto pixelFlags=Le(header,80,4),fourcc=Le(header,84,4);result.offset=128;
 if((pixelFlags&4)&&fourcc==0x30315844){
  Require(header.size()>=148&&fileBytes>=148&&Le(header,132,4)==3&&Le(header,136,4)==0&&Le(header,140,4)==1&&Le(header,144,4)<=4,"DDS DX10 array/cube/dimension/alpha mode invalid");
  auto format=Le(header,128,4);result.colorKnown=true;
  result.linear=(format!=29&&format!=72&&format!=78&&format!=99);
  result.format=(format==28||format==29)?4:(format==71||format==72)?10:(format==77||format==78)?12:
                format==80?26:format==83?27:(format==98||format==99)?25:0;
  result.offset=148;
 }else if((pixelFlags&4)&&fourcc==0x31545844){result.format=10;result.colorKnown=false;} // DXT1 / BC1
 else if((pixelFlags&4)&&fourcc==0x35545844){result.format=12;result.colorKnown=false;}  // DXT5 / BC3
 else if((pixelFlags&4)&&(fourcc==0x31495441||fourcc==0x55344342)){result.format=26;result.colorKnown=false;} // ATI1 / BC4U
 else if((pixelFlags&4)&&(fourcc==0x32495441||fourcc==0x55354342)){result.format=27;result.colorKnown=false;} // ATI2 / BC5U
 else if((pixelFlags&0x41)==0x41&&Le(header,88,4)==32&&Le(header,92,4)==0xff&&Le(header,96,4)==0xff00&&Le(header,100,4)==0xff0000&&Le(header,104,4)==0xff000000){result.format=4;result.colorKnown=false;}
 result.bytes=MipBytes(result.width,result.height,result.mips,result.format);
 Require(result.offset<=fileBytes&&result.bytes==fileBytes-result.offset,"DDS mip data extent differs");return result;
}
inline Layout LimitSize(Layout layout,unsigned maxSize){
 while(maxSize&&layout.mips>1&&std::max(layout.width,layout.height)>maxSize){
  const auto width=std::max(1u,layout.width/2),height=std::max(1u,layout.height/2);
  if(!NativeBaseSupported(width,height,layout.format))break;
  const auto skipped=MipBytes(layout.width,layout.height,1,layout.format);
  layout.offset+=skipped;
  layout.bytes-=skipped;
  layout.width=width;
  layout.height=height;
  --layout.mips;
 }
 return layout;
}
inline Bytes Header(unsigned width,unsigned height,unsigned mips,unsigned format,bool linear){
 auto bytes=MipBytes(width,height,mips,format);Require(bytes<=UINT32_MAX,"DDS mip data too large");Bytes result(148);memcpy(result.data(),"DDS ",4);
 auto put=[&](size_t at,uint32_t n){for(unsigned i=0;i<4;++i)result.at(at+i)=static_cast<unsigned char>(n>>(8*i));};
 put(4,124);put(8,0x1007|(format==4?8:0x80000)|(mips>1?0x20000:0));put(12,height);put(16,width);
 put(20,format==4?width*4:uint32_t(MipBytes(width,height,1,format)));put(28,mips);put(76,32);put(80,4);put(84,0x30315844);put(108,0x1000|(mips>1?0x400008:0));
 const uint32_t dxgi=format==4?(linear?28u:29u):format==10?(linear?71u:72u):format==12?(linear?77u:78u):format==26?80u:format==27?83u:(linear?98u:99u);
 put(128,dxgi);put(132,3);put(140,1);return result;
}
} // namespace EiemDdsTexture
