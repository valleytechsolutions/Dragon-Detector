// Registered after lv_init. Indexed images are expanded on demand; LVGL asks
// for RGB565+alpha scanlines, avoiding a second full-color image allocation.
static const PackedThemeLogo* dialArt(const void* source){
  for(const auto& item:packedThemeLogos)if(source==item.image)return &item;
  return nullptr;
}
static lv_res_t dialArtInfo(lv_img_decoder_t*,const void* source,lv_img_header_t* out){
  auto* item=dialArt(source);if(!item)return LV_RES_INV;
  *out=item->image->header;out->cf=LV_IMG_CF_TRUE_COLOR_ALPHA;return LV_RES_OK;
}
// This LVGL has no image cache (LV_IMG_CACHE_DEF_SIZE is 0): it opens and
// closes an image for every draw tile, and some pages draw two in each tile
// (Vector Potential's lock and mark, the Delta44 and Law Lock Tools radars).
// The two images drawn last stay expanded, 64 KB at most together, for the next
// tiles and frames; each returns its memory to the radios two seconds after its
// last draw.
static constexpr uint32_t DialArtBudget=64*1024;
struct DialArtKept {const PackedThemeLogo* item;uint8_t* bytes;uint32_t usedAt;};
static DialArtKept dialArtKept[2]={}; // [0] was drawn last
static void dialArtFree(DialArtKept& k){free(k.bytes);k={};}
static uint8_t* dialArtExpand(const PackedThemeLogo* item){
  auto* k=dialArtKept;
  if(k[1].item==item||!k[0].item){auto t=k[0];k[0]=k[1];k[1]=t;}
  if(k[0].item!=item){
    const uint32_t size=item->image->data_size;
    // A malformed/generated oversized image must never exhaust the radio heap.
    if(size>DialArtBudget)return nullptr;
    // The older image makes room, and the newer one too when both would pass the budget.
    dialArtFree(k[1]);if(k[0].item&&k[0].item->image->data_size+size>DialArtBudget)dialArtFree(k[0]);
    k[1]=k[0];k[0]={};
    auto* bytes=(uint8_t*)malloc(size);
    if(!bytes&&k[1].bytes){dialArtFree(k[1]);bytes=(uint8_t*)malloc(size);} // a kept image never costs a draw
    if(!bytes)return nullptr;
    if(!dragon::unpackBlock(item->bytes,item->length,bytes,size)){free(bytes);return nullptr;}
    k[0]={item,bytes,0};
  }
  k[0].usedAt=lv_tick_get();return k[0].bytes;
}
static lv_res_t dialArtOpen(lv_img_decoder_t*,lv_img_decoder_dsc_t* dsc){
  auto* item=dialArt(dsc->src);auto* bytes=item?dialArtExpand(item):nullptr;if(!bytes)return LV_RES_INV;
  dsc->user_data=bytes;dsc->img_data=nullptr;return LV_RES_OK;
}
static lv_res_t dialArtLine(lv_img_decoder_t*,lv_img_decoder_dsc_t* dsc,lv_coord_t x,lv_coord_t y,lv_coord_t length,uint8_t* out){
  const auto* item=dialArt(dsc->src);if(!item||!dsc->user_data||x<0||y<0||length<0||x+length>item->image->header.w||y>=item->image->header.h)return LV_RES_INV;
  const auto cf=item->format;
  unsigned bits=cf==LV_IMG_CF_INDEXED_1BIT?1:cf==LV_IMG_CF_INDEXED_2BIT?2:cf==LV_IMG_CF_INDEXED_4BIT?4:cf==LV_IMG_CF_INDEXED_8BIT?8:0;
  if(!bits)return LV_RES_INV;
  // Read the kept image, never a pointer an earlier open left in dsc.
  const auto* bytes=dialArtExpand(item);if(!bytes)return LV_RES_INV;
  const unsigned palette=(1u<<bits)*4,stride=(item->image->header.w*bits+7)/8;
  if(palette+(y+1)*stride>item->image->data_size)return LV_RES_INV;
  for(int i=0;i<length;++i){unsigned bit=(x+i)*bits,index=(bytes[palette+y*stride+bit/8]>>(8-bits-bit%8))&((1u<<bits)-1);
    const uint8_t* rgba=bytes+index*4;lv_color_t pixel=lv_color_make(rgba[2],rgba[1],rgba[0]);
    memcpy(out+i*3,&pixel,2);out[i*3+2]=rgba[3];
  }
  return LV_RES_OK;
}
static void dialArtClose(lv_img_decoder_t*,lv_img_decoder_dsc_t* dsc){dsc->user_data=nullptr;} // the image stays kept
bool prepareThemeLogos(){
  static bool initialized=false;if(initialized)return true;
  auto* decoder=lv_img_decoder_create();if(!decoder)return false;
  lv_timer_create([](lv_timer_t*){for(auto& k:dialArtKept)if(k.bytes&&lv_tick_elaps(k.usedAt)>2000)dialArtFree(k);},1000,nullptr);
  lv_img_decoder_set_info_cb(decoder,dialArtInfo);lv_img_decoder_set_open_cb(decoder,dialArtOpen);
  lv_img_decoder_set_read_line_cb(decoder,dialArtLine);lv_img_decoder_set_close_cb(decoder,dialArtClose);
  // LVGL rejects variable images with null data before consulting decoders.
  // RAW_ALPHA also prevents its built-in decoder from interpreting compressed
  // bytes as indexed pixels if our bounded allocation ever fails.
  for(const auto& item:packedThemeLogos){item.image->data=item.bytes;item.image->header.cf=LV_IMG_CF_RAW_ALPHA;}
  initialized=true;return true;
}
