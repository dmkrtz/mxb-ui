#pragma once
// The temporary cinematic override never changes the saved user preference.
inline bool showcaseRiderHidden(bool savedHidden,int group,bool cinematicOverride){
    return group==1?false:savedHidden||(group==0&&cinematicOverride);
}
inline bool showcaseAllowsFocus(bool closeup,bool riderHidden,bool walking){
    return closeup||(riderHidden&&!walking);
}
