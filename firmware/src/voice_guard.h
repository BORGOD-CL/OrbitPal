#pragma once
// CDC normally sends a heartbeat every 3 s. Standalone USB audio has no CDC requirement.
inline bool nativeLinkLost(bool live,bool streaming,bool cdc,unsigned requestAge,unsigned hostAge){
    return !cdc || hostAge>=8000 || (!live && !streaming && requestAge>=3500);
}
