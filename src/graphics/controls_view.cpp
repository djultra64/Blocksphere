#include "tetrisphere/controls_view.h"
#include "tetrisphere/menu_language.h"
#include "tetrisphere/achievements.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
namespace tetrisphere {
namespace {
constexpr unsigned white=0xFFFFFF,ivory=0xF4F0DE,orange=0xE6611E,yellow=0xF4DA32,cyan=0x49C8D6,teal=0x4E6263;
struct Point {int x,y;};
void rect(ControlsScene& s,int x,int y,int w,int h,unsigned color) {
 const int right=std::min(320,x+w),bottom=std::min(240,y+h);
 x=std::max(0,x);y=std::max(0,y);
 if(right>x && bottom>y)s.rectangles.push_back({x,y,right-x,bottom-y,color});
}
void line(ControlsScene& s,Point a,Point b,unsigned color,int width=1) {
 const int steps=std::max(std::abs(b.x-a.x),std::abs(b.y-a.y));
 for(int n=0;n<=steps;++n) {
  const double f=steps ? double(n)/steps:0;
  rect(s,std::lround(a.x+(b.x-a.x)*f),std::lround(a.y+(b.y-a.y)*f),width,width,color);
 }
}
void polygon(ControlsScene& s,std::initializer_list<Point> points,unsigned color) {
 const std::vector<Point> p(points);int top=240,bottom=0;
 for(auto v:p) {top=std::min(top,v.y);bottom=std::max(bottom,v.y);}
 for(int y=top;y<=bottom;++y) {
  std::vector<int> crossings;
  for(std::size_t i=0;i<p.size();++i) {
   auto a=p[i],b=p[(i+1)%p.size()];
   if((a.y<=y && b.y>y) || (b.y<=y && a.y>y))crossings.push_back(a.x+(y-a.y)*(b.x-a.x)/(b.y-a.y));
  }
  std::sort(crossings.begin(),crossings.end());
  for(std::size_t i=1;i<crossings.size();i+=2)rect(s,crossings[i-1],y,crossings[i]-crossings[i-1]+1,1,color);
 }
}
void circle(ControlsScene& s,int x,int y,int radius,unsigned color) {
 for(int dy=-radius;dy<=radius;++dy) {
  int dx=std::sqrt(radius*radius-dy*dy);rect(s,x-dx,y+dy,2*dx+1,1,color);
 }
}
std::string upper(std::string value) {
 for(auto& c:value)c=std::toupper(static_cast<unsigned char>(c));return value;
}
std::string local(std::string_view label) {
 return std::string(menu_translation(label));
}
void text(ControlsScene& s,int x,int y,std::string value,unsigned color=ivory,int font=0,int width=0,int scale=650) {
 // All PC menu text uses the original main-menu font at a fixed half size.
 // Layout owns available space; never squeeze a long label to fit.
 (void)font;(void)scale;
 s.texts.push_back({x,y,0,color,std::move(value),width,500});
}
void brackets(ControlsScene& s,int left,int top,int right,int bottom) {
 for(int x:{left,right-3})for(int y:{top,bottom-1})rect(s,x,y,4,2,yellow);
 for(int x:{left,right-1})for(int y:{top,bottom-3})rect(s,x,y,2,4,yellow);
}
void page_frame(ControlsScene& s,const char* title) {
 const std::array<Point,8> frame{{{26,22},{294,22},{300,28},{300,208},
 {294,214},{26,214},{20,208},{20,28}}};
 for(std::size_t n=0;n<frame.size();++n) {
  auto a=frame[n],b=frame[(n+1)%frame.size()];
  line(s,{a.x+1,a.y+1},{b.x+1,b.y+1},teal);line(s,a,b,ivory);
 }
 line(s,{28,44},{292,44},teal);line(s,{28,195},{292,195},teal);
 text(s,31,30,local(title),cyan,0,190);
}
void footer_action(ControlsScene& s,int x,int width,std::string_view label,bool selected,
                   const ControlsTextMeasure& measure={}) {
 auto localized=local(label);
 if(selected) {
  const int focus_width=measure ? measure(localized):width;
  brackets(s,x-4,197,x+focus_width+4,211);
 }
 text(s,x,200,std::move(localized),selected ? white:ivory,0,width);
}
}
ControlsScene compose_controls_view(const ControlsEditor& e,ControllerFamily navigation_family) {
 ControlsScene s;
 page_frame(s,"CONTROLS");
 // Every device uses the same authored pixel bitmap; labels remain family-aware.
 const auto family=e.display_family();
 text(s,155,30,local("LAYOUT"),e.focused()==0 ? white:ivory,2,42);
 std::string layout=e.pending().family_override=="auto" ? local("AUTO")+" ":"";
 layout+=family==ControllerFamily::Keyboard ? local("KEYS"):family==ControllerFamily::Xbox ? "XBOX":
   family==ControllerFamily::PlayStation ? "PS":"SWITCH";
 text(s,209,30,layout,e.focused()==0 ? white:yellow,2,72);
 if(e.focused()==0) {
  brackets(s,205,27,282,41);
  polygon(s,{{200,30},{195,34},{200,38}},yellow);polygon(s,{{286,30},{291,34},{286,38}},yellow);
 }
 const auto values=e.labels(family);
 const std::array<int,4> controls{{4+int(e.pending().bindings.confirm),4+int(e.pending().bindings.cancel),
 4+int(e.pending().bindings.face_up),int(e.pending().magic)}};
 constexpr const char* actions[]{"DROP SELECT","SLIDE BACK","RESTART PUZZLE","MAGIC"};
 for(int n=0;n<4;++n) {
  const int y=57+n*25;const bool selected=e.focused()==n+1;
  text(s,149,y,local(actions[n]),selected ? white:ivory,0,87);
  text(s,240,y,upper(values[n]),selected ? white:yellow,0,54);
  if(selected) {
   brackets(s,236,y-3,296,y+11);
   polygon(s,{{139,y},{144,y+4},{139,y+8}},yellow);
  }
 }
 if(e.focused()>=1 && e.focused()<=ControlsEditor::Magic) {
  const int control=controls[e.focused()-1];
  const std::array<Point,8> points{{{58,55},{110,55},{58,62},{110,62},{112,89},{119,82},{104,82},{112,74}}};
  const auto start=points[control];
  for(int x=start.x;x<140;x+=5)rect(s,x,47,1,1,teal);
  for(int y=47;y<57+(e.focused()-1)*25;y+=5)rect(s,140,y,1,1,teal);
  line(s,start,{start.x,47},teal);
  circle(s,start.x,start.y,3,yellow);
 }
 text(s,32,148,local("ZOOM IN"),ivory,2,43,580);
 text(s,78,148,upper(magic_control_label(family,MagicControl::LeftShoulder)),yellow,2,65,580);
 text(s,32,160,local("ZOOM OUT"),ivory,2,43,580);
 text(s,78,160,upper(magic_control_label(family,MagicControl::RightShoulder)),yellow,2,65,580);
 text(s,32,172,local("MOVE"),ivory,2,43,580);text(s,78,172,family==ControllerFamily::Keyboard ? local("ARROWS"):"D-PAD",yellow,2,65,580);
 text(s,32,184,local("PAUSE"),ivory,2,43,580);
 if(family==ControllerFamily::NintendoSwitch) {rect(s,78,187,7,1,yellow);rect(s,81,184,1,7,yellow);text(s,89,184,"PLUS",yellow,0,64,500);}
 else text(s,78,184,family==ControllerFamily::Keyboard ? "ENTER":family==ControllerFamily::PlayStation ? "OPTIONS":"MENU",yellow,2,65,580);
 const bool english=menu_language()==MenuLanguage::English;
 footer_action(s,35,english ? 64:73,"DEFAULTS",e.focused()==ControlsEditor::Defaults);
 footer_action(s,139,english ? 52:72,"DISCARD",e.focused()==ControlsEditor::Discard);
 footer_action(s,english ? 249:222,english ? 36:72,"APPLY",e.focused()==ControlsEditor::Apply);
 std::string status=e.saving() ? "SAVING":e.capturing() ? "PRESS BUTTON":e.status();
 if(status.empty()) {
  if(e.focused()>=1 && e.focused()<=ControlsEditor::Magic && std::count(controls.begin(),controls.end(),controls[e.focused()-1])>1)
   status="SHARED BUTTON";
  else if(e.focused()==ControlsEditor::RestartPuzzle && !e.dirty())status="PUZZLE ONLY";
  else status=e.dirty() ? "CHANGES NOT APPLIED":"SELECT ACTION";
 }
 const auto status_color=status.find("FAILED")!=std::string::npos || status.find("MUST DIFFER")!=std::string::npos
  ? orange:e.dirty() ? yellow:cyan;
 status=local(status);
 // Status wraps at word boundaries instead of scaling individual strings.
 if(status.size()>19) {
  auto split=status.rfind(' ',19);
  if(split!=std::string::npos) {text(s,149,174,status.substr(0,split),status_color,0,150);status=status.substr(split+1);}
 }
 text(s,149,184,status,status_color,0,150);
 const auto& applied=e.applied().bindings;
 text(s,31,223,upper(logical_action_label(navigation_family,applied,LogicalAction::Confirm))+" "+local("SELECT"),yellow,0,160,500);
 text(s,206,223,upper(logical_action_label(navigation_family,applied,LogicalAction::Cancel))+" "+local("BACK"),yellow,0,92,500);
 return s;
}
namespace {
// The guest font has a limited alphabet and a 64-byte scratch string.
std::string atlas(std::string_view value) {
 std::string result;
 for(unsigned char c:value) {
  if(c>='a' && c<='z') c-=32;
  if((c>='A' && c<='Z') || (c>='0' && c<='9')) result+=char(c);
  else if(!result.empty() && result.back()!=' ') result+=' ';
 }
 if(!result.empty() && result.back()==' ') result.pop_back();
 return result;
}
ControlsScene settings_page(const PCSettingsMenu& menu,ControllerFamily family,
                            const ControlsTextMeasure& measure,const achievements::Panel& panel) {
 ControlsScene s;
 page_frame(s,panel.active ? "RETROACHIEVEMENTS":"SETTINGS");
 const auto width=[&](std::string_view v){return measure ? measure(v):int(v.size())*7;};
 auto fit=[&](std::string v,int limit) {
  if(v.size()>63)v.resize(63);
  while(!v.empty() && width(v)>limit)v.pop_back();
  return v;
 };
 auto label=[&](int x,int y,std::string v,int max,unsigned color=ivory) {
  auto display=fit(v,max);
  if(!display.empty())text(s,x,y,display,color,0,max);
 };
 auto row=[&](int i,int y,std::string title) {
  bool focus=(panel.active ? panel.focus:menu.focused())==i;
  if(focus) {
   polygon(s,{{27,y},{32,y+4},{27,y+8}},yellow);
   brackets(s,35,y-4,290,y+12);
  }
  const unsigned color=focus ? white:ivory;
  if(panel.connected && fit(title,198)!=title) {
   const auto prefix=fit(title,188);
   label(42,y,prefix,188,color);
   const int x=42+(prefix.empty() ? 0:width(prefix));
   for(int n=0;n<3;++n)rect(s,x+1+n*3,y+6,2,2,color);
  } else label(42,y,title,panel.active && !panel.connected ? 112:198,color);
 };
 if(!panel.active) {
  const auto rows=menu.rows(family);
  row(0,83,local(rows[0]));
  row(1,116,rows[1]);
  footer_action(s,36,100,"BACK",menu.focused()==2,measure);
 } else {
  label(235,30,"CASUAL",59,yellow);
  if(!panel.connected) {
   row(0,64,local("USERNAME"));
   row(1,93,local("PASSWORD"));
   row(2,122,local("REMEMBER"));
   row(3,151,local("SIGN IN"));
   auto user=atlas(panel.username);
   if(panel.editing && panel.focus==0) {
    while(!user.empty() && (user.size()>63 || width(user)>115))user.erase(0,1);
   } else user=fit(user,115);
   label(161,64,user,115,yellow);
   const int dots=std::min<unsigned>(panel.password_length,22);
   for(int i=0;i<dots;++i)rect(s,161+i*5,96,3,3,yellow);
   for(int i=0;i<2;++i) {
    const int n=i ? dots*5:user.empty() ? 0:width(user);
    if(panel.editing && panel.focus==i)rect(s,162+n,63+29*i,2,10,cyan);
    else if(!n)rect(s,161,72+29*i,112,1,teal);
   }
   label(161,122,local(panel.remember ? "ON":"OFF"),108,yellow);
   if(panel.status.empty() && panel.focus<2)label(35,178,local("KEYBOARD"),242,cyan);
  } else {
   const int count=int(panel.entries.size());
   const int earned=int(std::count_if(panel.entries.begin(),panel.entries.end(),[](auto& e){return e.unlocked;}));
   label(32,51,atlas(panel.username),117,ivory);
   label(157,51,local("EARNED")+" "+std::to_string(earned)+" "+local("OF")+" "+std::to_string(count),136,cyan);
   const int first=std::max(0,std::min(panel.focus,count-1)/4*4);
   for(int i=first;i<std::min(count,first+4);++i) {
    const int y=72+(i-first)*18;
    const auto& entry=panel.entries[i];
    row(i,y,atlas(entry.title));
    if(entry.unlocked) {
     line(s,{246,y+4},{249,y+7},yellow,2);
     line(s,{249,y+7},{255,y},yellow,2);
    }
    label(262,y,std::to_string(entry.points),24,entry.unlocked ? yellow:cyan);
   }
   if(panel.focus<count) {
    std::string desc=atlas(panel.entries[panel.focus].description);
    for(int y=143;y<=169 && !desc.empty();y+=13) {
     auto part=fit(desc,250);
     if(part.empty())break;
     if(part.size()<desc.size() && desc[part.size()]!=' ') {
      auto space=part.rfind(' ');
      if(space!=std::string::npos && space>0)part.resize(space);
     }
     label(35,y,part,250,ivory);
     desc.erase(0,part.size());
     if(!desc.empty() && desc.front()==' ')desc.erase(0,1);
    }
   }
   footer_action(s,35,119,"SIGN OUT",panel.focus==count,measure);
   if(count) {
    auto range=std::to_string(first+1);
    if(first+1<count)range+=" "+local("TO")+" "+std::to_string(std::min(count,first+4));
    label(183,200,range,106,cyan);
   }
  }
  if(!panel.status.empty() || panel.busy)
   label(35,panel.connected ? 182:178,local(panel.busy ? "CONNECTING":panel.status),250,yellow);
 }
 const auto prompt=[&](LogicalAction action){return upper(logical_action_label(family,menu.settings().bindings,action));};
 if(panel.connected && panel.focus<int(panel.entries.size())) {
  if(panel.entries.size()>4)label(31,222,local("LEFT RIGHT PAGE"),165,yellow);
 } else if(!panel.busy)label(31,222,panel.editing ? "ENTER "+local("DONE"):prompt(LogicalAction::Confirm)+" "+local("SELECT"),165,yellow);
 label(201,222,(panel.editing ? "ESC":prompt(LogicalAction::Cancel))+" "+local("BACK"),99,yellow);
 return s;
}
}
ControlsScene compose_graphics_view(const PCSettingsMenu& menu,ControllerFamily family,
                                   const ControlsTextMeasure& measure) {
 if(menu.root()) {
#ifdef TETRISPHERE_LINUX_DEMO
  return settings_page(menu,family,measure,achievements::snapshot());
#else
  return settings_page(menu,family,measure,{});
#endif
 }
 ControlsScene s;
 page_frame(s,"GRAPHICS");
 const auto rows=menu.rows(family);
 if (rows.size()<9) return s;
 for (int row=0;row<PCSettingsMenu::Apply;++row) {
  const int y=51+row*19;
  const bool selected=menu.focused()==row;
  text(s,35,y,local(rows[row]),selected ? white:ivory,0,136);
  text(s,188,y,local(menu.value(row)),selected ? white:yellow,0,102);
  if (selected) {
   brackets(s,183,y-3,297,y+11);
   polygon(s,{{27,y},{32,y+4},{27,y+8}},yellow);
   polygon(s,{{179,y},{174,y+4},{179,y+8}},yellow);
   polygon(s,{{290,y},{295,y+4},{290,y+8}},yellow);
  }
 }
 const bool english=menu_language()==MenuLanguage::English;
 if (menu.exit_pending()) {
  footer_action(s,35,72,rows[PCSettingsMenu::Apply],menu.focused()==PCSettingsMenu::Apply,measure);
  footer_action(s,119,73,rows[PCSettingsMenu::BackOrDiscard],menu.focused()==PCSettingsMenu::BackOrDiscard,measure);
  footer_action(s,205,89,rows[PCSettingsMenu::KeepEditing],menu.focused()==PCSettingsMenu::KeepEditing,measure);
 } else {
  footer_action(s,139,73,rows[PCSettingsMenu::Apply],menu.focused()==PCSettingsMenu::Apply,measure);
  footer_action(s,english ? 249:222,english ? 36:72,rows[PCSettingsMenu::BackOrDiscard],
                menu.focused()==PCSettingsMenu::BackOrDiscard,measure);
 }
 std::string status=menu.status();
 if (status.empty()) {
  if (menu.dirty()) status=menu.restart_changes() ? "APPLY THEN RESTART":"CHANGES NOT APPLIED";
  else status=menu.restart_required(menu.focused()) ? "APPLIES AFTER RESTART":"APPLIES NOW";
 }
 const auto status_color=status.find("FAILED")!=std::string::npos ? orange
  : menu.dirty() || status=="APPLIES AFTER RESTART" || status=="SAVED RESTART REQUIRED" ? yellow:cyan;
 text(s,31,183,local(status),status_color,0,250);
 if (menu.focused()<PCSettingsMenu::Apply)
  text(s,31,222,local("LEFT RIGHT CHANGE"),yellow,0,168);
 else
  text(s,31,222,upper(logical_action_label(family,menu.settings().bindings,LogicalAction::Confirm))+
       " "+local("SELECT"),yellow,0,168);
 text(s,206,222,upper(logical_action_label(family,menu.settings().bindings,LogicalAction::Cancel))+
      " "+local("BACK"),yellow,0,92);
 return s;
}

}
