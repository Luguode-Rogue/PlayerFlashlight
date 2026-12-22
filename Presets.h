#pragma once
#include <vector>
#include <charconv>
#include <string_view>
#include "Options.h"

// Main stays editable through the existing MCM pages. Library holds the
// personal values, read-only starting point, masked edits and eight copies.
namespace Library {
using Texts=std::vector<std::string>;
using Values=std::vector<int>;
struct Recipe {
    const char* name;
    int range,brightness,size,soft,nearDm,retain,start,speed,bounce,align,ms,r,g,b;
};
constexpr Recipe recipes[]={
    {"自然均衡",80,27,85,130,30,20,45,100,0,0,50,100,100,100},
    {"柔光漫游",60,21,110,165,40,15,30,120,4,0,50,100,100,100},
    {"均匀远射",100,30,75,125,30,15,79,100,0,0,50,100,100,100},
    {"广角搜屋",35,19,135,155,30,15,25,130,6,0,50,100,100,100},
    {"贴墙检修",20,16,90,175,20,10,15,150,0,0,50,100,100,100},
    {"地堡探索",65,23,65,135,40,10,55,110,3,0,50,100,100,100},
    {"荒野搜索",120,30,95,130,40,15,60,95,0,0,50,100,100,100},
    {"极远聚光",200,34,25,150,30,10,90,65,0,1,50,100,100,100},
    {"林间寻路",75,24,120,160,50,20,40,115,0,0,50,100,100,100},
    {"过肩瞄准",100,28,55,135,30,15,65,100,0,2,25,100,100,100},
    {"快速突入",45,24,105,145,30,10,40,125,0,1,0,100,100,100},
    {"远距警戒",155,31,40,130,40,10,75,85,0,2,80,100,100,100},
    {"暗夜求生",40,14,60,180,30,20,15,160,0,0,50,100,100,100},
    {"暖色旧灯",50,23,90,145,30,20,30,125,5,0,50,100,85,65},
    {"冷白探照",135,32,50,135,40,15,70,95,0,0,50,80,90,100},
    {"轻量照明",70,21,85,120,0,60,40,110,0,0,50,100,100,100},
};
constexpr const char* categories[]={"射程","亮度","光圈与柔边","近墙保护","距离衰减","方向","颜色","阴影","反弹光","灯具分类"};
constexpr const char* legacy[]={"个人设置","旧版均匀远射","旧版户外搜索","旧版室内柔光"};
constexpr int globals=-1;
int category(std::string_view k){
    if(k=="bEnabled" || k=="bAdvanced" || k=="bLog" || k=="bAlignDebug")return globals;
    if(k=="iMode")return -2;
    if(k=="bExtend" || (k.ends_with("Distance") && k!="iShadowDistance"))return 0;
    if(k.ends_with("Brightness"))return 1;
    if(k=="bCone" || k=="iSize" || k=="bSoft" || k=="iSoft")return 2;
    if(k=="bNear" || k=="iNear" || k=="iRetain")return 3;
    if(k=="bCurve" || k=="iStart" || k=="iSpeed" || k=="bFit" || k.starts_with("iX") || k.starts_with("iY"))return 4;
    if(k.substr(1).starts_with("Align"))return 5;
    if(k=="bTint" || k=="iRed" || k=="iGreen" || k=="iBlue")return 6;
    if(k.find("Shadow")!=k.npos || k=="iDepth" || k=="iWidth" || k.ends_with("Bias"))return 7;
    if(k.ends_with("Mode") || k=="bUnknown")return 9;
    return 8;
}
Options make(int id){
    const auto& r=recipes[id-1];
    Options o;
    o.bAdvanced=o.bBrightness=o.bCone=o.bSoft=o.bCurve=1;
    o.iDistance=r.range;o.iBrightness=r.brightness;o.iSize=r.size;o.iSoft=r.soft;
    o.bNear=r.nearDm>0;if(o.bNear)o.iNear=r.nearDm;
    o.iRetain=r.retain;o.iStart=r.start;o.iSpeed=r.speed;
    o.bBounce=r.bounce>0;if(o.bBounce)o.iBounce=r.bounce;
    o.bAlign=o.bAlignFirst=r.align>0;if(o.bAlign)o.iAlign=r.align;
    o.iAlignMs=r.ms;
    o.bTint=r.r!=100 || r.g!=100 || r.b!=100;
    o.iRed=r.r;o.iGreen=r.g;o.iBlue=r.b;
    return o;
}
Texts fieldNames(std::monostate){
    Texts names;
    Options{}.load([&](const char* k,int,int,int){names.push_back(k);});
    return names;
}
Values fieldFlags(std::monostate){
    Values flags;
    Options{}.load([&](const char* k,int,int,int){flags.push_back(k[0]=='b');});
    return flags;
}
Values values(Options o){
    Values v;
    o.load([&](const char*,int x,int,int){v.push_back(x);});
    return v;
}
bool unpack(const Values& v,Options& o){
    size_t i=0;bool ok=true;
    o.load([&](const char*,int& x,int lo,int hi){
        if(i>=v.size() || v[i]<lo || v[i]>hi)ok=false;
        else x=v[i++];
    });
    return ok && i==v.size();
}
bool curveOK(const Options& o){
    return !o.bAdvanced || o.iMode || !o.bFit ||
        (o.iX1<o.iX2 && o.iX2<o.iX3 && o.iX3<o.iX4 &&
         o.iY1>=o.iY2 && o.iY2>=o.iY3 && o.iY3>=o.iY4);
}
// Fixed-width v1 values in Options::load order, offset from the field minimum.
// Keep each MCM string below 255 bytes, including its source ID.
std::string encode(Options o,int source=0){
    std::string s=std::format("V1{:02}",source);
    o.load([&](const char*,int x,int lo,int hi){
        s+=std::format("{:0{}X}",x-lo,hi-lo>255?3:2);
    });
    return s;
}
bool number(std::string_view s,int& x,int base=10){
    auto end=s.data()+s.size();
    auto r=std::from_chars(s.data(),end,x,base);
    return r.ec==std::errc{} && r.ptr==end;
}
bool decode(std::string_view s,Options& o,int& source){
    if(s.size()<4 || !s.starts_with("V1") || !number(s.substr(2,2),source) || source<0 || source>16)return false;
    s.remove_prefix(4);
    bool ok=true;
    o.load([&](const char*,int& x,int lo,int hi){
        size_t n=hi-lo>255?3:2;int v{};
        if(s.size()<n || !number(s.substr(0,n),v,16) || v<0 || v>hi-lo){ok=false;return;}
        x=v+lo;s.remove_prefix(n);
    });
    return ok && s.empty();
}
Values decodeMain(std::monostate,std::string s){
    Options o;int source;
    return decode(s,o,source)?values(o):Values{};
}
struct Session {
    int id=0,mask=0;
    bool locked(int n)const{return n>=0 && (mask&(1<<n));}
    std::string pack()const{return std::format("P{:02}{:04}",id,mask);}
    bool parse(std::string_view s){
        return s.size()==7 && s.front()=='P' && number(s.substr(1,2),id) && id>=0 && id<=24 &&
            number(s.substr(3),mask) && mask>=0 && mask<1024;
    }
    std::string label(int mode)const{
        if(id<0 || id>24)return "编号无效";
        if(!id)return legacy[mode];
        return id<=16?recipes[id-1].name:std::format("自定义 {}",id-16);
    }
    std::string locks()const{
        std::string s;
        for(int n=0;n<10;++n)if(locked(n))s+=std::string(" ")+categories[n];
        return s.empty()?"无":s;
    }
};
void exclude(Options& o,const Options& p){
    if(p.iPipMode==1)o.iPipMode=1;
    if(p.iHeadMode==1)o.iHeadMode=1;
    if(p.iGunMode==1)o.iGunMode=1;
    if(p.iArmorMode==1)o.iArmorMode=1;
    if(!p.bUnknown)o.bUnknown=0;
}
// Select the protected fields from the second argument. With capture=true,
// retain the underlying draft before changing locks, including hidden values.
Options merge(Options edited,const Options& protectedValues,Session s,bool capture=false){
    auto v=values(protectedValues);
    size_t i=0;
    edited.load([&](const char* k,int& x,int,int){
        if(s.locked(category(k)))x=v[i];
        ++i;
    });
    edited.iMode=0;
    if(!capture){
        exclude(edited,protectedValues);
        // A personal per-lamp distance or brightness needs custom mode.
        // Do not activate the other channel's dormant override as a side effect.
        auto honor=[&](int& mode,int pm,int& dist,int& bright){
            if(mode==1)return;
            const bool d=s.locked(0) && pm==2 && dist;
            const bool b=s.locked(1) && pm==2 && bright;
            if(s.locked(0) && pm!=2)dist=0;
            if(s.locked(1) && pm!=2)bright=0;
            if(mode!=2 && (d || b)){mode=2;dist=d;bright=b;}
        };
        auto& p=protectedValues;
        honor(edited.iPipMode,p.iPipMode,edited.bPipDistance,edited.bPipBrightness);
        honor(edited.iArmorMode,p.iArmorMode,edited.bArmorDistance,edited.bArmorBrightness);
        honor(edited.iGunMode,p.iGunMode,edited.bGunDistance,edited.bGunBrightness);
        honor(edited.iHeadMode,p.iHeadMode,edited.bHeadDistance,edited.bHeadBrightness);
    }
    return edited;
}
void preserveGlobals(Options& o,const Options& main){
    o.bEnabled=main.bEnabled;o.bAdvanced=main.bAdvanced;
    o.bAlignDebug=main.bAlignDebug;o.bLog=main.bLog;
}
std::string summary(const Options& o){
    return std::format("射程{} 亮度{} 半径{}",
        o.bExtend?std::to_string(o.iDistance)+"米":"继承",
        o.bBrightness?std::to_string(o.iBrightness)+"%":"继承",
        o.bCone?std::to_string(o.iSize)+"%":"继承");
}

std::string get(const char* path,const char* key,const char* def="empty"){
    char buf[256]{};
    GetPrivateProfileStringA("Library",key,def,buf,sizeof(buf),path);
    return buf;
}
bool resolve(const char* path,Options& main,Session& current){
    if(!current.parse(get(path,"sSession","P000000")))return false;
    if(!current.id)return true;
    Options personal,base,draft;
    int source;
    if(!decode(get(path,"sPersonal"),personal,source) ||
       !decode(get(path,"sBase"),base,source) ||
       !decode(get(path,"sDraft"),draft,source))return false;
    if(current.id>16){
        Options slot;
        int index=current.id-16;
        auto bank=get(path,std::format("iBank{}",index).c_str(),"0");
        if(bank!="0" && bank!="1")return false;
        auto key=std::format("{}{}",bank=="1"?"sCopy":"sSlot",index);
        if(!decode(get(path,key.c_str()),slot,source))return false;
    }
    main=merge(main,personal,current);
    return true;
}
bool isLocked(std::monostate,std::string token,int index){
    Session s;
    return !s.parse(token) || (s.id && (index==-1 || (index>=0 && index<10 && s.locked(index))));
}
// The first twelve fields map to Library in settings.ini. A single string
// result is a read-only notice. A full reply also carries Main and feedback.
Texts action(std::monostate,int op,int slot,Values input,Texts db){
    Options main,personal,base,draft,saved;
    Session s;
    int origin=0,source=0;
    if(db.size()!=12 || !unpack(input,main) || slot<1 || slot>8 || !s.parse(db[0]))
        return {"手电参数或预设索引无效，请检查 Main 和 Library"};
    auto& record=db[3+slot];
    auto slotName=std::format("自定义 {}",slot);
    bool occupied=record!="empty" && !record.empty();
    if(op==19){
        if(s.id==16+slot)return {"使用中的方案不能删除，请先切换"};
        if(!occupied)return {slotName+" 为空"};
        if(!confirm({},200+slot))return {"5 秒内再次点击删除 "+slotName};
        record="empty";
        db.push_back(encode(main));db.push_back("已删除 "+slotName);return db;
    }
    if(op==17 || op==21){
        if(!occupied)return {slotName+" 为空"};
        if(!decode(record,saved,origin) || !curveOK(saved))
            return {slotName+" 数据损坏，请确认后删除或覆盖"};
        if(op==21)return {slotName+" · "+(origin?recipes[origin-1].name:"个人")+" "+summary(saved)};
    }
    bool dirty=false;
    if(s.id){
        if(!decode(db[1],personal,source) || !decode(db[2],base,source) || !decode(db[3],draft,source))
            return {"个人备份或试用记录损坏，请检查 Library"};
        draft=merge(main,draft,s,true);
        main=merge(draft,personal,s);
        preserveGlobals(base,main);
        exclude(base,personal);
        dirty=values(draft)!=values(base);
    }else{
        personal=main;
        personal.iMode=0;
    }
    if(op==20){
        if(!main.bEnabled)return {"玩家手电优化已关闭"};
        if(!main.bAdvanced)return {"基础模式，请在快速调整开启高级调整"};
        return {s.label(main.iMode)+(dirty?" · 未保存 ":" ")+summary(main)+" 锁定 "+s.locks()};
    }
    if(op==23)return {"锁定 "+s.locks()+" · "+summary(personal)};
    if(op==24){
        if(!curveOK(main))return {"曲线节点无效，未保存快照"};
        return {encode(main),"snapshot"};
    }
    std::string msg;
    if(op>=30 && op<40){
        const int n=op-30;
        s.mask^=1<<n;
        if(s.id)main=merge(draft,personal,s);
        msg=std::string(categories[n])+(s.locked(n)?" 已锁定个人值":" 已解锁");
    }else if(op==18){
        if(main.iMode){
            // Materialize the legacy recipe without changing the personal backup.
            int mode=main.iMode;
            main.iMode=0;
            main.iDistance=mode==1?100:mode==2?120:50;
            main.bBrightness=main.bCurve=1;
            main.iBrightness=mode==3?20:30;
            main.iStart=mode==1?79:mode==2?60:35;
            main.iSpeed=100;
            main.bNear=main.bFit=main.bSoft=main.bCone=main.bTint=0;
            main.bPipDistance=main.bGunDistance=main.bArmorDistance=main.bHeadDistance=0;
            main.bPipBrightness=main.bGunBrightness=main.bArmorBrightness=main.bHeadBrightness=0;
            main.bBounce=mode==3;
            if(main.bBounce){main.iBounce=8;main.iSpread=30;main.iReach=15;main.iSmooth=120;}
        }
        if(!main.bAdvanced || !main.bEnabled)return {"请先开启手电优化和高级调整"};
        if(!curveOK(main))return {"曲线节点无效，未保存"};
        if(occupied && !confirm({},100+slot))return {"5 秒内再次点击覆盖 "+slotName};
        record=encode(main,source);
        base=draft=main;
        s.id=16+slot;
        main=merge(draft,personal,s);
        msg="已保存并切换至 "+slotName;
    }else if(op==22){
        if(!s.id)return {"当前没有试用预设"};
        if(dirty && !confirm({},300))return {"再次点击放弃未保存调整。可先另存，取消请返回"};
        draft=base;
        main=merge(base,personal,s);
        msg="已还原 "+s.label(0);
    }else if((op>=0 && op<=17) || (op>=25 && op<=27)){
        if(dirty && !confirm({},400+(op==17?40+slot:op)))
            return {"有未保存调整。可先另存，5 秒内重复选择放弃调整，返回取消"};
        if(op==0 || op>=25){
            preserveGlobals(personal,main);
            main=personal;main.iMode=op==0?0:op-24;
            s.id=0;
        }else{
            if(!main.bEnabled || !main.bAdvanced)return {"请先开启手电优化和高级调整"};
            s.id=op==17?16+slot:op;
            source=op==17?origin:op;
            base=op==17?saved:make(op);
            preserveGlobals(base,main);
            exclude(base,personal);
            draft=base;
            main=merge(base,personal,s);
        }
        msg=s.label(main.iMode)+" "+summary(main);
        if(s.id && s.mask)msg+=" 锁定 "+s.locks();
    }else return {"未知预设操作"};
    if(!curveOK(main))return {"曲线节点无效，操作取消"};
    db[0]=s.pack();
    if(s.id){
        db[1]=encode(personal);
        db[2]=encode(base,source);
        db[3]=encode(draft,source);
    }
    db.push_back(encode(main));db.push_back(msg);
    return db;
}
} // namespace Library
