#include "habbit_runtime.h"
#include "page_ui.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
std::string reserve_number(double value,int decimals,bool spanish){
  char buffer[64];if(std::abs(value)>=1e12)snprintf(buffer,sizeof(buffer),"%.4g",value);else snprintf(buffer,sizeof(buffer),"%.*f",decimals,value);
  std::string text(buffer);const auto point=text.find('.');if(spanish && point!=std::string::npos)text[point]=',';
  if(text.find('e')==std::string::npos){const size_t first=text.front()=='-'?1:0;size_t end=point==std::string::npos?text.size():point;while(end>first+3){end-=3;text.insert(end,1,spanish?'.':',');}}
  return text;
}
}
void HabbitRuntime::render_reserve_widget_(){
  reserve_card_=reserve_percent_=nullptr;reserve_slots_.clear();reserve_fills_.clear();
  const auto &config=widget_layout_.reserve;if(config.entity.empty())return;
  reserve_card_=panel(root_,0,LV_OPA_TRANSP,18);lv_obj_set_pos(reserve_card_,WIDGET_LEFT,GOAL_TOP);lv_obj_set_size(reserve_card_,WIDGET_WIDTH,CALENDAR_HEIGHT);
  theme_widget_surface_(reserve_card_,18);
  lv_obj_add_flag(reserve_card_,LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(reserve_card_,widget_history_event_,LV_EVENT_CLICKED,this);
  auto *icon_font=load_mdi_font(64);const auto *glyph=find_mdi_icon(config.icon);
  auto *icon=label(reserve_card_,icon_font?icon_font:mdi_icons_,glyph?glyph->glyph:"",theme_widget_fg_(WHITE),0,0,76);lv_obj_align(icon,LV_ALIGN_LEFT_MID,23,0);
  auto *number_font=offline_font_;for(const auto &[name,font]:badge_fonts_)if(name=="space_grotesk")number_font=font;
  auto *title_font=calendar_title_font_?calendar_title_font_:offline_font_;
  // Heading and slots occupy y=32..100, centered in the 132 px card.
  const bool es=header_.language=="es";constexpr int top=32,track_top=78;
  auto *title=label(reserve_card_,title_font,config.title.empty()?(es?"Nivel":"Level"):config.title.c_str(),theme_widget_fg_(WHITE),118,top,WIDGET_WIDTH-118-168,LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(title,lv_font_get_line_height(title_font->get_lv_font()));lv_label_set_long_mode(title,LV_LABEL_LONG_DOT);
  reserve_percent_=label(reserve_card_,number_font,"--",theme_widget_fg_(WHITE),WIDGET_WIDTH-150,top,126,LV_TEXT_ALIGN_RIGHT);
  const int inner=WIDGET_WIDTH-118-24-4*(config.segments-1);
  for(int i=0;i<config.segments;++i){
    const int left=i*inner/config.segments+i*4,width=(i+1)*inner/config.segments-i*inner/config.segments;
    auto *slot=panel(reserve_card_,theme_widget_fg_(WHITE),26,2);lv_obj_set_pos(slot,118+left,track_top);lv_obj_set_size(slot,width,22);lv_obj_set_style_clip_corner(slot,true,0);
    auto *fill=panel(slot,0x91CFA3,LV_OPA_COVER,2);lv_obj_set_pos(fill,0,0);lv_obj_set_size(fill,width,22);reserve_slots_.push_back(slot);reserve_fills_.push_back(fill);
  }
  refresh_reserve_widget_();
}
void HabbitRuntime::refresh_reserve_widget_(){
  if(!reserve_card_)return;
  const auto &config=widget_layout_.reserve;const auto *watch=find_(config.entity,"");double value=NAN;
  if(watch && watch->fresh){const char *start=watch->state.c_str();char *end=nullptr;const double parsed=std::strtod(start,&end);if(end!=start){while(*end && std::isspace(static_cast<unsigned char>(*end)))++end;if(!*end && std::isfinite(parsed))value=parsed;}}
  const bool available=std::isfinite(value),es=header_.language=="es";
  const double ratio=available?std::clamp(value/config.capacity,0.0,1.0):0;
  const uint32_t color=ratio>.5+1e-12?0x91CFA3:ratio>=.2-1e-12?0xE4AE72:0xD9827B;
  for(size_t i=0;i<reserve_fills_.size();++i){
    const int width=std::lround(lv_obj_get_style_width(reserve_slots_[i],LV_PART_MAIN)*std::clamp(ratio*config.segments-i,0.0,1.0));
    lv_obj_set_width(reserve_fills_[i],std::max(1,width));lv_obj_update_flag(reserve_fills_[i],LV_OBJ_FLAG_HIDDEN,!available || !width);lv_obj_set_style_bg_color(reserve_fills_[i],lv_color_hex(ratio > .5f ? theme_progress_(color) : color),0);
  }
  auto percent=reserve_number(std::round(ratio*10000)/100,2,es);while(!percent.empty() && percent.back()=='0')percent.pop_back();if(!percent.empty() && (percent.back()=='.' || percent.back()==','))percent.pop_back();
  page_ui::text_if_changed(reserve_percent_,available?(percent+"%").c_str():"--");lv_obj_set_style_text_opa(reserve_percent_,available?255:160,0);
}
}
