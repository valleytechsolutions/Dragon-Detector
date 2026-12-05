"""Check Captain's production RTC code without changing the host or a device clock."""
from pathlib import Path
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
work=root/'.work/chain-rtc-tests';work.mkdir(parents=True,exist_ok=True)
driver=(root/'firmware/src/board_chain_captain.cpp').read_text(encoding='utf-8')
driver=driver[driver.index('static bool rtcRead'):driver.rfind('#endif')]
source=r'''
#include "wearable.h"
#include <cassert>
#include <cstring>
#include <ctime>
#include <cstdio>
#include <initializer_list>
#ifdef _WIN32
tm* gmtime_r(const time_t* value,tm* result){*result=*gmtime(value);return result;}
#endif
bool rtcAvailable=false;
struct {template<class... T>void printf(const char*,T...){}}Serial;
struct I2C{
 uint8_t rtc[256]{};bool present=true;int failRead=-1,failWrite=-1;
 bool readRegister(uint8_t address,uint8_t reg,uint8_t* out,size_t count,unsigned){
  assert(address==0x32);if(!present||(failRead>=reg&&failRead<int(reg+count)))return false;memcpy(out,rtc+reg,count);return true;
 }
 bool writeRegister(uint8_t address,uint8_t reg,const uint8_t* in,size_t count,unsigned){
  assert(address==0x32&&reg!=0x1f); // No PMIC writes or backup charging on Captain's L0 rail.
  if(!present||reg==failWrite)return false;
  if(reg==0x1d){assert(count==1);rtc[reg]&=*in;}else memcpy(rtc+reg,in,count);return true;
 }
};
struct{I2C In_I2C;}M5;
''' + driver + r'''
int main(){
 auto& b=M5.In_I2C;uint32_t result=0;
 b.present=false;boardSensorsBegin();assert(!rtcAvailable&&!boardReadRtc(result));
 b.present=true;b.rtc[0x1d]=0x86;b.rtc[0x1e]=0x40;boardSensorsBegin();assert(rtcAvailable);
 assert(b.rtc[0x1d]==0x86&&b.rtc[0x1e]==0x40&&!boardReadRtc(result));
 for(auto date:{dragon::Calendar{2000,1,1,0,0,0},dragon::Calendar{2028,2,29,23,59,59},dragon::Calendar{2099,12,31,23,59,59}}){
  auto epoch=dragon::dateEpoch(date);assert(boardWriteRtc(epoch)&&boardReadRtc(result)&&result==epoch);
 }
 assert(!boardWriteRtc(0));
 const uint32_t epoch=dragon::dateEpoch({2026,12,5,10,30,0});assert(boardWriteRtc(epoch));
 for(int reg:{0x1d,0x1e,0x10}){b.failRead=reg;assert(!boardWriteRtc(epoch));assert(!boardReadRtc(result));b.failRead=-1;assert(boardWriteRtc(epoch));}
 for(int reg:{0x1d,0x1e,0x10}){b.failWrite=reg;assert(!boardWriteRtc(epoch));b.failWrite=-1;assert(boardWriteRtc(epoch));}
 for(int flag:{0x40,0x80}){b.rtc[0x1e]|=flag;assert(!boardReadRtc(result));assert(boardWriteRtc(epoch));}
 b.rtc[0x1d]|=2;assert(!boardReadRtc(result));assert(boardWriteRtc(epoch));
 b.rtc[0x10]=0x6a;assert(!boardReadRtc(result));assert(boardWriteRtc(epoch));
 b.rtc[0x13]=3;assert(!boardReadRtc(result));assert(boardWriteRtc(epoch));
 b.rtc[0x14]=0x31;b.rtc[0x15]=0x02;assert(!boardReadRtc(result));
 puts("PASS Captain RTC UTC/leap-year/century bounds, invalid oscillator/date rejection, I2C failures, readback and no PMIC/charging writes");
}
'''
(work/'rtc.cpp').write_text(source,encoding='utf-8')
subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++17','-UNDEBUG','-I'+str(root/'firmware/include'),str(work/'rtc.cpp'),'-o',str(work/'rtc.exe')],check=True)
subprocess.run([str(work/'rtc.exe')],check=True)
