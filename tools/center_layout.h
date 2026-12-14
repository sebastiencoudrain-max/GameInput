#pragma once
#include <windows.h>
namespace center_layout {
inline int Clamp(int position,int content,int viewport){
    const int limit=content>viewport?content-viewport:0;
    return position<0?0:position>limit?limit:position;
}
inline int ScrollTarget(int command,int position,int content,int viewport,int track){
    switch(command){
    case SB_LINEUP:position-=32;break;
    case SB_LINEDOWN:position+=32;break;
    case SB_PAGEUP:position-=viewport;break;
    case SB_PAGEDOWN:position+=viewport;break;
    case SB_THUMBTRACK:case SB_THUMBPOSITION:position=track;break;
    case SB_TOP:position=0;break;
    case SB_BOTTOM:position=content;break;
    }
    return Clamp(position,content,viewport);
}
}
