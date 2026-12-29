#pragma once
// State Council General Office, 国办发明电〔2026〕10号. Day numbers are 1-based, CST.
struct BreakCN { int first,last; const char *en,*zh; };
static constexpr BreakCN cn2027[]={
    {1,3,"New Year","元旦"},{36,44,"Spring Festival","春节"},
    {93,95,"Qingming","清明节"},{121,125,"Labour Day","劳动节"},
    {160,160,"Dragon Boat","端午节"},{258,258,"Mid-Autumn","中秋节"},
    {274,280,"National Day","国庆节"}
};
inline bool makeupDay(int day){return day==31||day==45||day==128||day==269||day==282;}
inline const BreakCN* nextBreak(int day){
    for(auto& h:cn2027)if(day<=h.last)return &h;
    return nullptr;
}
