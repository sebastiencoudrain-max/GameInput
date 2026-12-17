#pragma once
// Original, Xbox Series-inspired vector artwork. No external images or assets.
// GDI+ is used by this diagnostic executable only, never by gameinput.dll.
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>

namespace controller_visual {
using namespace Gdiplus;
inline Color C(int r,int g,int b){return Color(255,r,g,b);}
inline Color Green(){return C(87,218,132);}
inline Color Dim(){return C(156,169,186);}
inline float Unit(float v){return std::isfinite(v)?(std::max)(-1.f,(std::min)(1.f,v)):0.f;}
inline bool Press(const GameInputGamepadState& s,GameInputGamepadButtons bit){return (s.buttons&bit)!=0;}
inline void Ell(Graphics& g,float x,float y,float w,float h,Color c)
{SolidBrush b(c);g.FillEllipse(&b,x,y,w,h);}
inline void Ring(Graphics& g,float x,float y,float w,float h,Color c,float width=1.f)
{Pen p(c,width);g.DrawEllipse(&p,x,y,w,h);}
inline void RoundPath(GraphicsPath& p,RectF r,float radius)
{
    const float d=radius*2;
    p.AddArc(r.X,r.Y,d,d,180.f,90.f);p.AddArc(r.GetRight()-d,r.Y,d,d,270.f,90.f);
    p.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0.f,90.f);p.AddArc(r.X,r.GetBottom()-d,d,d,90.f,90.f);
    p.CloseFigure();
}
inline void Round(Graphics& g,RectF r,float radius,Color top,Color bottom,Color outline)
{
    GraphicsPath p;RoundPath(p,r,radius);
    LinearGradientBrush b(r,top,bottom,LinearGradientModeVertical);g.FillPath(&b,&p);
    Pen pen(outline,1.f);g.DrawPath(&pen,&p);
}
inline void Text(Graphics& g,const wchar_t* t,RectF r,float size,Color color,bool center=false,bool bold=false)
{
    FontFamily family(L"Segoe UI");
    Font font(&family,size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
    SolidBrush brush(color);StringFormat format;
    format.SetAlignment(center?StringAlignmentCenter:StringAlignmentNear);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    g.DrawString(t,-1,&font,r,&format,&brush);
}
inline void BodyPath(GraphicsPath& p)
{
    p.StartFigure();
    p.AddBezier(303.f,224.f,348.f,209.f,389.f,226.f,441.f,226.f);
    p.AddLine(441.f,226.f,559.f,226.f);
    p.AddBezier(559.f,226.f,611.f,226.f,652.f,209.f,697.f,224.f);
    p.AddBezier(697.f,224.f,750.f,235.f,771.f,281.f,789.f,341.f);
    p.AddBezier(789.f,341.f,808.f,405.f,831.f,475.f,807.f,518.f);
    p.AddBezier(807.f,518.f,789.f,552.f,753.f,558.f,723.f,538.f);
    p.AddBezier(723.f,538.f,694.f,519.f,673.f,475.f,636.f,470.f);
    p.AddBezier(636.f,470.f,568.f,461.f,432.f,461.f,364.f,470.f);
    p.AddBezier(364.f,470.f,327.f,475.f,306.f,519.f,277.f,538.f);
    p.AddBezier(277.f,538.f,247.f,558.f,211.f,552.f,193.f,518.f);
    p.AddBezier(193.f,518.f,169.f,475.f,192.f,405.f,211.f,341.f);
    p.AddBezier(211.f,341.f,229.f,281.f,250.f,235.f,303.f,224.f);
    p.CloseFigure();
}
inline void Body(Graphics& g)
{
    // Raised shell with soft shadow, curved grips and a subtle matte highlight.
    Ell(g,220,519,560,39,Color(52,0,0,0));
    GraphicsPath p;BodyPath(p);
    GraphicsState shadowState=g.Save();g.TranslateTransform(0,5);
    SolidBrush shadow(Color(210,5,8,11));g.FillPath(&shadow,&p);g.Restore(shadowState);
    LinearGradientBrush fill(RectF(175,213,650,340),C(67,69,72),C(19,21,24),LinearGradientModeVertical);
    g.FillPath(&fill,&p);Pen edge(C(89,93,98),1.6f);g.DrawPath(&edge,&p);
    // Faint stipple on the grips, clipped to the silhouette.
    GraphicsState saved=g.Save();g.SetClip(&p);
    SolidBrush dots(Color(26,202,206,210));
    for(int y=431;y<545;y+=6)for(int x=190;x<811;x+=6)
        if((x<310 || x>690) && ((x+y)%12==0))g.FillEllipse(&dots,float(x),float(y),1.4f,1.4f);
    g.Restore(saved);
    GraphicsPath highlight;highlight.AddBezier(257.f,270.f,285.f,223.f,336.f,230.f,395.f,239.f);
    highlight.AddLine(395.f,239.f,605.f,239.f);
    highlight.AddBezier(605.f,239.f,664.f,230.f,715.f,223.f,743.f,270.f);
    Pen soft(Color(88,190,195,199),1.4f);g.DrawPath(&soft,&highlight);
}
inline void Shoulder(Graphics& g,float x,float y,const wchar_t* label,bool down)
{
    Round(g,RectF(x,y,143,32),12,down?Green():C(69,72,76),down?C(29,128,64):C(24,26,28),down?C(146,255,177):C(92,96,101));
    Text(g,label,RectF(x,y,143,32),15,down?C(9,43,22):C(216,218,220),true,true);
}
inline void Trigger(Graphics& g,float x,float y,float v,const wchar_t* label)
{
    v=(std::max)(0.f,Unit(v));
    Round(g,RectF(x,y,120,31),12,C(61,64,69),C(13,15,18),C(81,84,89));
    if(v>0.001f){
        GraphicsState saved=g.Save();GraphicsPath clip;RoundPath(clip,RectF(x,y,120,31),12);g.SetClip(&clip);
        LinearGradientBrush fill(RectF(x,y,120,31),C(85,226,137),C(33,137,72),LinearGradientModeVertical);
        g.FillRectangle(&fill,x,y,120*v,31.f);g.Restore(saved);
    }
    wchar_t text[32];swprintf_s(text,L"%ls %3.0f%%",label,double(v)*100.0);
    Text(g,text,RectF(x,y,120,31),14,C(242,246,247),true,true);
}
inline void Face(Graphics& g,float cx,float cy,const wchar_t* label,Color ink,bool pressed)
{
    if(pressed){Ell(g,cx-23,cy-23,46,46,Color(74,ink.GetR(),ink.GetG(),ink.GetB()));Ring(g,cx-21,cy-21,42,42,ink,2.1f);}
    Ell(g,cx-19,cy-17,38,38,C(10,12,14));
    LinearGradientBrush b(RectF(cx-17,cy-19,34,34),pressed?ink:C(62,64,68),pressed?ink:C(24,26,30),LinearGradientModeVertical);
    g.FillEllipse(&b,cx-17,cy-19,34.f,34.f);
    Ring(g,cx-17,cy-19,34,34,pressed?C(222,239,231):C(85,89,95),1.f);
    Text(g,label,RectF(cx-17,cy-19,34,34),21,pressed?C(12,21,22):ink,true,true);
}
inline void Small(Graphics& g,float cx,float cy,const wchar_t* label,bool pressed,bool supported=true)
{
    Ell(g,cx-13,cy-13,26,26,C(13,16,19));
    Ell(g,cx-11,cy-12,22,22,pressed?Green():C(62,66,71));
    Ring(g,cx-11,cy-12,22,22,pressed?C(164,255,186):C(83,87,91));
    const Color glyph=supported?(pressed?C(11,43,25):C(208,211,216)):C(117,123,131);
    Pen pen(glyph,1.35f);
    if(label[0]==L'=') {
        g.DrawRectangle(&pen,cx-5,cy-6,9.f,7.f);
        g.DrawRectangle(&pen,cx-2,cy-3,9.f,7.f);
    } else if(label[0]==L'\u2261') {
        for(int i=-1;i<=1;++i)g.DrawLine(&pen,cx-5,cy+3.f*i,cx+5,cy+3.f*i);
    } else {
        g.DrawLine(&pen,cx,cy-6,cx,cy+3);
        g.DrawLine(&pen,cx-3,cy-3,cx,cy-6);g.DrawLine(&pen,cx+3,cy-3,cx,cy-6);
        g.DrawLine(&pen,cx-5,cy+1,cx-5,cy+5);g.DrawLine(&pen,cx+5,cy+1,cx+5,cy+5);g.DrawLine(&pen,cx-5,cy+5,cx+5,cy+5);
    }
}
inline void Stick(Graphics& g,float cx,float cy,float x,float y,bool clicked)
{
    x=Unit(x);y=Unit(y);
    Ell(g,cx-49,cy-49,98,98,C(12,14,17));
    Ring(g,cx-49,cy-49,98,98,C(83,87,91),1.3f);
    Ring(g,cx-43,cy-43,86,86,C(45,48,53));
    const float dx=x*18,dy=-y*18;
    const float sx=cx+dx,sy=cy+dy;
    Ell(g,sx-33,sy-30,66,66,C(8,10,12));
    LinearGradientBrush b(RectF(sx-31,sy-34,62,62),C(87,90,94),C(20,22,25),LinearGradientModeVertical);
    g.FillEllipse(&b,sx-31,sy-34,62.f,62.f);
    Ring(g,sx-31,sy-34,62,62,clicked?Green():C(107,111,115),clicked?3.f:1.5f);
    Ell(g,sx-23,sy-26,46,46,C(39,42,45));
    Ring(g,sx-22,sy-25,44,44,C(69,73,78),1.1f);
    if(clicked)Ell(g,sx-5,sy-8,10,10,Green());
}
inline void Dpad(Graphics& g,float cx,float cy,const GameInputGamepadState& s)
{
    Ell(g,cx-49,cy-49,98,98,C(12,14,16));
    // Hybrid faceted disc: four active wedges, diagonals show both directions.
    const PointF outer[]={ {cx-18,cy-43},{cx+18,cy-43},{cx+43,cy-18},{cx+43,cy+18},
        {cx+18,cy+43},{cx-18,cy+43},{cx-43,cy+18},{cx-43,cy-18} };
    SolidBrush base(C(51,54,59));g.FillPolygon(&base,outer,8);
    Pen border(C(112,115,119),1.3f);g.DrawPolygon(&border,outer,8);
    const GameInputGamepadButtons bits[]={GameInputGamepadDPadUp,GameInputGamepadDPadRight,
        GameInputGamepadDPadDown,GameInputGamepadDPadLeft};
    const Color shades[]={C(89,93,98),C(62,66,71),C(40,43,48),C(72,75,80)};
    for(int i=0;i<4;++i){
        const int a=2*i,b=a+1,prev=(a+7)%8,next=(b+1)%8;
        // Split each bevel at its midpoint, so adjoining directions do not
        // overwrite each other (notably visible on diagonal presses).
        PointF first((outer[prev].X+outer[a].X)/2,(outer[prev].Y+outer[a].Y)/2);
        PointF last((outer[b].X+outer[next].X)/2,(outer[b].Y+outer[next].Y)/2);
        PointF wedge[]={PointF(cx,cy),first,outer[a],outer[b],last};
        SolidBrush fill(Press(s,bits[i])?Green():shades[i]);g.FillPolygon(&fill,wedge,5);
    }
    Ell(g,cx-12,cy-12,24,24,C(45,48,52));
    const wchar_t* labels[]={L"^",L">",L"v",L"<"};
    const PointF loc[]={{cx,cy-29},{cx+29,cy},{cx,cy+29},{cx-29,cy}};
    for(int i=0;i<4;++i)Text(g,labels[i],RectF(loc[i].X-10,loc[i].Y-10,20,20),15,
        Press(s,bits[i])?C(8,35,20):C(201,205,209),true,true);
}
inline void AxisCard(Graphics& g,float x,float y,const wchar_t* label,float a,float b,float trigger,bool pressed)
{
    Round(g,RectF(x,y,162,183),12,C(31,43,57),C(23,32,44),C(53,70,88));
    Text(g,label,RectF(x+12,y+7,138,25),16,C(228,236,243),false,true);
    wchar_t text[64];
    swprintf_s(text,L"X  %+.3f",double(Unit(a)));Text(g,text,RectF(x+12,y+41,138,24),17,C(197,214,228));
    swprintf_s(text,L"Y  %+.3f",double(Unit(b)));Text(g,text,RectF(x+12,y+70,138,24),17,C(197,214,228));
    swprintf_s(text,L"Trigger  %.3f",double((std::max)(0.f,Unit(trigger))));
    Text(g,text,RectF(x+12,y+103,138,24),15,Dim());
    Round(g,RectF(x+12,y+131,138,8),4,C(55,69,83),C(55,69,83),C(55,69,83));
    if(trigger>0){SolidBrush fill(Green());g.FillRectangle(&fill,x+12,y+131,138*(std::max)(0.f,Unit(trigger)),8.f);}
    Text(g,pressed?L"STICK CLICK: ON":L"STICK CLICK: OFF",RectF(x+12,y+151,138,22),13,pressed?Green():Dim(),false,true);
}
inline void Draw(Graphics& g,const GameInputGamepadState& sample,bool valid)
{
    GameInputGamepadState s=valid?sample:GameInputGamepadState{};
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    // Rear triggers first, then the main shell and front bumper surfaces.
    Trigger(g,282,188,s.leftTrigger,L"LT");Trigger(g,598,188,s.rightTrigger,L"RT");
    Body(g);
    Shoulder(g,269,225,L"LB",Press(s,GameInputGamepadLeftShoulder));
    Shoulder(g,588,225,L"RB",Press(s,GameInputGamepadRightShoulder));
    // Xbox Series front layout: upper-left stick, lower-right stick, hybrid D-pad.
    Stick(g,331,330,s.leftThumbstickX,s.leftThumbstickY,Press(s,GameInputGamepadLeftThumbstick));
    Stick(g,577,413,s.rightThumbstickX,s.rightThumbstickY,Press(s,GameInputGamepadRightThumbstick));
    Dpad(g,424,413,s);
    Face(g,673,287,L"Y",C(244,204,62),Press(s,GameInputGamepadY));
    Face(g,629,330,L"X",C(72,167,248),Press(s,GameInputGamepadX));
    Face(g,717,330,L"B",C(242,93,94),Press(s,GameInputGamepadB));
    Face(g,673,373,L"A",C(91,211,107),Press(s,GameInputGamepadA));
    // Guide and Share are visually present but explicitly unavailable in XInput.
    Ell(g,477,249,46,46,C(10,12,15));Ell(g,480,252,40,40,C(210,214,218));
    Text(g,L"X",RectF(480,252,40,40),25,C(56,60,65),true,true);
    Small(g,454,321,L"=",Press(s,GameInputGamepadView));
    Small(g,546,321,L"\u2261",Press(s,GameInputGamepadMenu));
    Small(g,500,355,L"\u2191",false,false);
    AxisCard(g,20,319,L"LEFT STICK",s.leftThumbstickX,s.leftThumbstickY,s.leftTrigger,Press(s,GameInputGamepadLeftThumbstick));
    AxisCard(g,818,319,L"RIGHT STICK",s.rightThumbstickX,s.rightThumbstickY,s.rightTrigger,Press(s,GameInputGamepadRightThumbstick));
    Text(g,L"VIEW",RectF(426,336,56,19),11,Dim(),true);
    Text(g,L"MENU",RectF(518,336,56,19),11,Dim(),true);
    Text(g,L"SHARE",RectF(474,371,52,19),10,C(138,144,151),true);
}
}
