#pragma once
#include "protocol.h"
namespace esphome::aldes_usb::protocol {
struct Secondary {
 uint8_t page{0}; std::array<double, 57> values{}; uint8_t count{0};
};
// Offsets refer to complete frames, including the header. No historical dates inferred.
inline bool decode_secondary(const Frame &f, bool aqua, Secondary &out) {
 if(!valid_frame(f.bytes.data(),f.size)) return false;
 Secondary r; r.page=f.opcode(); const auto *p=f.bytes.data();
 if(r.page==0x20 && f.size==41){r.count=2;r.values[0]=le16(p+5);r.values[1]=le16(p+9);}
 else if(r.page==0x22 && f.size==112){
  r.count=57;
  for(unsigned i=0;i<4;i++)r.values[i]=le16(p+9+2*i)/100.0;
  r.values[4]=le16(p+87)/1000.0;r.values[5]=le16(p+89)/1000.0;
  for(unsigned i=0;i<15;i++)r.values[6+i]=le16(p+17+2*i)/(i<2?10.0:1.0);
  for(unsigned i=0;i<10;i++){
   r.values[21+i]=le16(p+47+2*i);r.values[31+i]=le16(p+67+2*i);
   r.values[41+i]=p[97+i];
  }
  for(unsigned i=0;i<6;i++)r.values[51+i]=p[91+i];
 }
 else if(r.page==0x24 && f.size==87){
  r.count=aqua?17:8;
  if(aqua){
   const unsigned off[]={45,47,49,59,67,61}; // Outside, DHW top/bottom, Th3, ThoR1, HP.
   for(unsigned i=0;i<6;i++)r.values[i]=int16_t(le16(p+off[i]))/100.0;
   r.values[6]=le16(p+41)/10.0;r.values[7]=le16(p+43)/10.0;
   const unsigned probes[]={51,53,57}; // Th5, Th6, Th4.
   for(unsigned i=0;i<3;i++)r.values[8+i]=int16_t(le16(p+probes[i]))/100.0;
   r.values[11]=int16_t(le16(p+63))/100.0; // S16LE displayed pressure, in bar.
   for(unsigned i=0;i<4;i++)r.values[13+i]=le16(p+29+2*i); // Refrigeration valve target/actual angles, degrees.
  }
  else {r.values[0]=int16_t(le16(p+45))/100.0;r.values[1]=le16(p+41)/10.0;r.values[2]=le16(p+43)/10.0;const unsigned off[]={51,53,59,67};for(unsigned i=0;i<4;i++)r.values[3+i]=int16_t(le16(p+off[i]))/100.0;}
  r.values[aqua?12:7]=le16(p+39)/10.0;
 }
 else if(r.page==0x26 && f.size==175){r.count=8;for(unsigned i=0;i<3;i++){r.values[i]=le32(p+149+4*i);r.values[4+i]=le32(p+161+4*i)/1000.0;}r.values[3]=r.values[0]+r.values[1]+r.values[2];r.values[7]=r.values[4]+r.values[5]+r.values[6];}
 else return false;
 out=r;return true;
}
}
