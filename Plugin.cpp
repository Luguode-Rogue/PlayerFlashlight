#include <F4SE/Impl/PCH.h>
#include <F4SE/API.h>
#include <F4SE/Interfaces.h>
#include <F4SE/Version.h>
#include <REL/Trampoline.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/B/BipedAnim.h>
#include <RE/S/ShadowSceneNode.h>
#include <RE/B/BSShadowLight.h>
#include <RE/B/BSShadowFrustumLight.h>
#include <memory>
#include <RE/N/NiPointLight.h>
#include <RE/N/NiRTTI.h>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <vector>
#include <mutex>

#include <RE/P/PowerArmor.h>
#include <RE/U/UI.h>
#include <RE/M/MenuOpenCloseEvent.h>
#include <RE/B/BSScript_Internal_VirtualMachine.h>
#include <RE/B/BSScriptUtil.h>
#include <RE/B/bhkPickData.h>
#include <RE/T/TESObjectCELL.h>
#include <RE/P/PlayerCamera.h>
#include <RE/N/NiNode.h>
#include <RE/N/NiCamera.h>
#include <RE/S/SendHUDMessage.h>
#include <format>
#include <Windows.h>
#undef ERROR
#include "Options.h"

namespace {
constexpr auto name = "PlayerFlashlight";
constexpr float metre = 69.99125f;
constexpr float falloffPower = 1.947216537f;
std::mutex gate;
Options options;
unsigned generation=0;
bool compareOriginal=false;
std::string statusText="尚未识别到玩家手电";
int activeGroup=0;
ULONGLONG statusTime=0;
void reload();
using Tag=std::monostate;
void notify(std::string text){
    F4SE::GetTaskInterface()->AddTask([text=std::move(text)]{
        RE::SendHUDMessage::ShowHUDMessage(text.c_str(),nullptr,false,false);
    });
}
std::string status(Tag){
    std::scoped_lock lock(gate);
    if(compareOriginal) return "临时对照原灯";
    if(!options.bEnabled) return "玩家手电优化已关闭";
    return statusTime && (RE::UI::GetSingleton()->GameIsPaused() || GetTickCount64()-statusTime<1500) ? statusText : "未检测到点亮的玩家手电";
}
int group(Tag){
    std::scoped_lock lock(gate);
    return statusTime && (RE::UI::GetSingleton()->GameIsPaused() || GetTickCount64()-statusTime<1500) ? activeGroup : 0;
}
bool confirm(Tag,int op){
    static int pending=0;
    static ULONGLONG until=0;
    std::scoped_lock lock(gate);
    auto now=GetTickCount64();
    if(op==pending && now<=until){pending=0;return true;}
    pending=op;until=now+5000;
    return false;
}
}
#include "Presets.h"
namespace {
Library::Session session;
bool editing=false;
bool beginEdit(Tag){
    std::scoped_lock lock(gate);
    if(editing)return false;
    editing=true;
    return true;
}
void endEdit(Tag){
    std::scoped_lock lock(gate);
    editing=false;
}
void toggle(Tag){
    std::scoped_lock lock(gate);
    compareOriginal=!compareOriginal;
    ++generation;
    notify(compareOriginal?"临时对照原灯":"已结束原灯对照");
}
void applyNow(Tag){F4SE::GetTaskInterface()->AddTask([]{reload();});}
bool bind(RE::BSScript::IVirtualMachine* vm){
    vm->BindNativeMethod("PFControls","LampStatus",status);
    vm->BindNativeMethod("PFControls","LampGroup",group);
    vm->BindNativeMethod("PFControls","Confirm",confirm);
    vm->BindNativeMethod("PFControls","ToggleCompare",toggle);
    vm->BindNativeMethod("PFControls","ApplyNow",applyNow);
    vm->BindNativeMethod("PFControls","FieldNames",Library::fieldNames);
    vm->BindNativeMethod("PFControls","FieldFlags",Library::fieldFlags);
    vm->BindNativeMethod("PFControls","BeginEdit",beginEdit);
    vm->BindNativeMethod("PFControls","EndEdit",endEdit);
    vm->BindNativeMethod("PFControls","PresetAction",Library::action);
    vm->BindNativeMethod("PFControls","DecodeMain",Library::decodeMain);
    vm->BindNativeMethod("PFControls","IsLocked",Library::isLocked);
    return true;
}
void endCompare(){
    std::scoped_lock lock(gate);
    if(compareOriginal){compareOriginal=false;++generation;}
}
void reload()
{
    constexpr auto path="Data\\MCM\\Settings\\PlayerFlashlight.ini";
    Options next;
    bool invalid=false;
    char filespec[1024];
    if (!GetFullPathNameA(path,sizeof(filespec),filespec,nullptr)) {
        REX::ERROR("Cannot resolve MCM settings path ({})",GetLastError());
        return;
    }
    auto attr=GetFileAttributesA(filespec);
    auto err=GetLastError();
    if (attr==INVALID_FILE_ATTRIBUTES && err!=ERROR_FILE_NOT_FOUND && err!=ERROR_PATH_NOT_FOUND) {
        REX::ERROR("Cannot read {} ({}); settings unchanged",path,err);
        return;
    }
    if (attr!=INVALID_FILE_ATTRIBUTES) {
        next.load([&](const char* key,int& value,int low,int high){
            char buf[64]{};
            if (!GetPrivateProfileStringA("Main",key,"",buf,sizeof(buf),filespec)) return;
            char* end{};
            double n=std::strtod(buf,&end);
            if (*end || !std::isfinite(n) || n<low || n>high || std::trunc(n)!=n) {
                REX::ERROR("Invalid Main/{}={} in {}; settings unchanged",key,buf,path);
                invalid=true;
            } else value=static_cast<int>(n);
        });
    }
    Library::Session selected;
    if(attr!=INVALID_FILE_ATTRIBUTES && !Library::resolve(filespec,next,selected)){
        REX::ERROR("Invalid Library profile or slot {}, settings unchanged",selected.id);
        notify(std::format("手电预设 {} 数据不完整，设置未应用",selected.label(0)));
        return;
    }
    if (!Library::curveOK(next)){
        REX::ERROR("Curve nodes must increase in distance and not increase in intensity");
        notify("曲线距离须递增、亮度不能上升，本次配置未应用");
        return;
    }
    if (invalid){notify("手电配置无效，请查看日志");return;}
    std::scoped_lock guard(gate);
    statusTime=0;
    session=selected;
    options=next;
    REX::INFO("Profile {} locks={}",session.label(next.iMode),session.mask);
    ++generation;
    REX::INFO("MCM applied: enabled={}, extend={}, minimum={}m, advanced={}, mode={}",
        next.bEnabled,next.bExtend,next.iDistance,next.bAdvanced,next.iMode);
}

struct PauseEvents : RE::BSTEventSink<RE::MenuOpenCloseEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent& event,
        RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
        if(event.opening && std::string_view(event.menuName)=="PauseMenu"){
            endCompare();
            std::scoped_lock lock(gate);
            if(statusTime)statusTime=GetTickCount64();
        }
        if (!event.opening && std::string_view(event.menuName)=="PauseMenu")
            F4SE::GetTaskInterface()->AddTask([]{reload();});
        return RE::BSEventNotifyControl::kContinue;
    }
};
void clearScene();
void message(F4SE::MessagingInterface::Message* msg)
{
    if(msg->type==F4SE::MessagingInterface::kPreLoadGame || msg->type==F4SE::MessagingInterface::kNewGame){clearScene();return;}
    if (msg->type!=F4SE::MessagingInterface::kGameDataReady || !msg->data) return;
    static PauseEvents events;
    auto* ui=RE::UI::GetSingleton();
    if (!ui) {
        REX::ERROR("UI missing at GameDataReady; cannot subscribe to MCM close");
        return;
    }
    ui->RegisterSink<RE::MenuOpenCloseEvent>(&events);
    reload();
}

enum class Kind { Pip, Head, Armor, Gun, Unknown };
constexpr const char* names[]{"Pip-Boy","Helmet","Power armor","Weapon","Unclassified"};
Kind classify(RE::PlayerCharacter* player, RE::NiLight* src, std::string_view tag)
{
    if (tag=="weapon") return Kind::Gun;
    if (tag=="Pip-Boy / helmet" && !RE::PowerArmor::ActorInPowerArmor(*player))
        return Kind::Pip;
    const auto* id=src->GetName().c_str();
    if (_strnicmp(id,"defaultPipboyLight",18)==0 || _strnicmp(id,"PipboyLight",11)==0)
        return Kind::Pip;
    if (tag=="Pip-Boy / helmet" || tag=="headgear / mounted")
        return RE::PowerArmor::ActorInPowerArmor(*player)?Kind::Armor:Kind::Head;
    return Kind::Unknown;
}

struct Tuning {
    bool ownBright=false, fit=false, enabled=true, tint=false, cone=false, edge=false, curve=false, dim=false;
    float reach=0, brightness=1, scale=1, power=falloffPower, size=1, softness=1;
    RE::NiColor rgb{1,1,1};
    explicit Tuning(Kind kind) {
        const auto& o=options;
        if (o.bExtend) reach=o.iDistance*metre;
        if (!o.bAdvanced) return;
        struct Group { int mode,customLight,light,customRange,range; };
        const Group groups[]{
            {o.iPipMode,o.bPipBrightness,o.iPipBrightness,o.bPipDistance,o.iPipDistance},
            {o.iHeadMode,o.bHeadBrightness,o.iHeadBrightness,o.bHeadDistance,o.iHeadDistance},
            {o.iArmorMode,o.bArmorBrightness,o.iArmorBrightness,o.bArmorDistance,o.iArmorDistance},
            {o.iGunMode,o.bGunBrightness,o.iGunBrightness,o.bGunDistance,o.iGunDistance},
            {0,0,0,0,0}
        };
        auto g=groups[static_cast<int>(kind)];
        if (g.mode==1 || (kind==Kind::Unknown && (!o.bUnknown ||
            std::any_of(std::begin(groups),std::end(groups),[](auto v){return v.mode==1;})))) {
            enabled=false;
            return;
        }
        const bool preset=o.iMode!=0;
        if (o.bExtend) {
            if (preset) reach=(o.iMode==1?100:o.iMode==3?50:120)*metre;
            else if (g.mode==2 && g.customRange) reach=g.range*metre;
        }
        dim=preset || o.bBrightness;
        ownBright=!preset && g.mode==2 && g.customLight && dim;
        brightness=preset?(o.iMode==3?.20f:.30f):(g.mode==2 && g.customLight?g.light:o.iBrightness)*0.01f;
        fit=!preset && o.bFit;
        curve=preset || o.bCurve || fit;
        if (curve) {
            // OG 285BF42..285BF93: 1 - saturate(A+B*pow(distance/radius,C)).
            float t=preset?(o.iMode==1?0.78814934f:o.iMode==3?.35f:.60f):
                (o.iStart==79?0.78814934f:o.iStart*0.01f);
            if (!preset) power*=100.f/o.iSpeed;
            scale=1.f/(1.f-std::pow(t,power));
        }
        cone=!preset && o.bCone && o.iSize!=100;
        size=o.iSize*0.01f;
        edge=!preset && o.bSoft && o.iSoft!=100;
        softness=o.iSoft*0.01f;
        tint=!preset && o.bTint;
        rgb={o.iRed*0.01f,o.iGreen*0.01f,o.iBlue*0.01f};
    }
};

using Lights = RE::BSTArray<RE::NiPointer<RE::BSLight>>;
using Update = uint32_t (*)(RE::ShadowSceneNode*, Lights*, RE::BSCullingProcess*);
Update original;

// Fallout 4 1.10.163: both queue paths submit non-shadow, shadow and special
// arrays. Each caller stores EAX at scene +148/14C/150, despite the void wrapper.
constexpr uintptr_t sites[]{0x2810346,0x281035E,0x2810376,0x28106A8,0x28106C0,0x28106D8};
bool supported(const F4SE::QueryInterface* api)
{
    return api && !api->IsEditor() && api->RuntimeVersion()==F4SE::RUNTIME_1_10_163
        && api->F4SEVersion()==REL::Version{0,6,23,0};
}

struct Equipment {
    RE::PlayerCharacter* player;
    RE::NiAVObject* roots[2]{};
    RE::BipedAnim* models[2]{};
    explicit Equipment(RE::PlayerCharacter* p) : player(p)
    {
        if (!p) return;
        for (int i=0;i<2;++i) {
            roots[i]=p->Get3D(i!=0);
            models[i]=p->GetBiped(i!=0).get();
        }
    }

    const char* identify(RE::BSLight& lamp, RE::NiLight* src) const
    {
        if (!player || !src) return nullptr;
        // ShowPipboyLight (RVA EB9410) owns the C38/C40 pair on OG.
        if (player->pipboyLight.get()==&lamp || player->niPipboyLight.get()==src)
            return "Pip-Boy / helmet";
        // OG 1C1054 reads ExtraLight, 1C108F registers the BSLight via EB1280.
        // EB0FC8..EB0FEC chooses the active view and forwards its source.
        bool viewLight=player->firstPersonLight.get()==&lamp || player->thirdPersonLight.get()==&lamp;
        bool projected=lamp.GetShape()==RE::BSLight::Shape::kCone || lamp.projectedTexture;
        if (!projected && !viewLight) return nullptr;
        // Check ancestry before inspecting names. Scene lights and NPC lights
        // do not need equipment lookups or string matching.
        if (!viewLight) {
            bool owned=false;
            for (RE::NiAVObject* node=src;node;node=node->parent) {
                if (node==roots[0] || node==roots[1] ||
                    (models[0] && node==models[0]->root) || (models[1] && node==models[1]->root)) {
                    owned=true;
                    break;
                }
            }
            if (!owned) return nullptr;
        }
        bool mounted=false, gun=false, named=false;
        for (RE::NiAVObject* node=src;node;node=node->parent) {
            std::string_view n=node->GetName();
            auto has=[n](std::string_view token) {
                return std::search(n.begin(),n.end(),token.begin(),token.end(),
                    [](unsigned char a,unsigned char b){ return std::tolower(a)==std::tolower(b); })!=n.end();
            };
            if (has("muzzle") || has("tracer") || has("electricarc") || has("gunfire") ||
                has("tarc") || has("lightning")) return nullptr;
            named |= has("headlamp") || has("flashlight") || has("headlight") || has("pipboylight");
            for (int i=0;i<2;++i) {
                if (node==roots[i] || (models[i] && node==models[i]->root)) {
                    if (gun) return "weapon";
                    if (viewLight && projected) return "equipped view light";
                    if (mounted || named) return gun ? "weapon" : "headgear / mounted";
                    return nullptr;
                }
                if (!models[i]) continue;
                auto& parts=models[i]->object;
                if (node==parts[static_cast<int>(RE::BIPED_OBJECT::kWeaponGun)].partClone.get() ||
                    node==parts[static_cast<int>(RE::BIPED_OBJECT::kWeaponHand)].partClone.get()) gun=true;
                for (int slot : {0,1,2,16,17,18}) mounted |= parts[slot].partClone.get()==node;
                mounted |= gun;
            }
        }
        return viewLight && (projected || named) ? "equipped view light" : nullptr;
    }
};

// Restore only fields still owned by this instance. External changes such
// as fades become the new input instead of compounding our own multiplier.
struct Field {
    float base{},last{};
    bool active=false;
    void capture(float v) {
        if (!active || v!=last) base=v;
    }
    void set(float& slot,float value) {
        last=value;
        active=true;
        slot=value;
    }
    void multiply(float& slot,float factor) {
        capture(slot);
        set(slot,base*factor);
    }
    void raise(float& slot,float minimum) {
        capture(slot);
        set(slot,std::max(base,minimum));
    }
    void restore(float& slot) {
        if (active && slot==last) slot=base;
        active=false;
    }
};

// Fit the single native radial envelope once per range, keeping the cutoff
// at the real lamp radius. Sampling nodes more heavily improves local fidelity.
void fitCurve(Tuning& t,float metres){
    const auto& o=options;
    const float x[]={0.f,float(o.iX1),float(o.iX2),float(o.iX3),float(o.iX4)};
    const float y[]={1.f,o.iY1*.01f,o.iY2*.01f,o.iY3*.01f,o.iY4*.01f};
    int n=1;
    while(n<5 && x[n]<metres)++n;
    float best=1e9f;
    for(int k=1;k<=80;k++){
        const float exponent=.1f*k;
        float basis[40],goal[40];
        int count=0;
        for(int i=1;i<=n;i++){
            float end=i==n?metres:x[i], v=i==n?0.f:y[i];
            for(int j=1;j<=8;j++){
                float a=j*.125f;
                basis[count]=1.f-std::pow(std::lerp(x[i-1],end,a)/metres,exponent);
                goal[count++]=std::lerp(y[i-1],v,a);
            }
        }
        for(int j=0;j<=95;j++){
            float factor=1.f/(1.f-std::pow(.01f*j,exponent)),error=0;
            for(int i=0;i<count;i++){
                float diff=std::min(1.f,basis[i]*factor)-goal[i];
                error+=diff*diff*((i%8)==7?4.f:1.f);
            }
            if(error<best){best=error;t.power=exponent;t.scale=factor;}
        }
    }
}
// Only game-thread tasks query Havok or attach/detach lights.
using Vec=RE::NiPoint3;
struct Sample {
    RE::NiPointer<RE::ShadowSceneNode> scene;
    RE::NiPointer<RE::NiPointLight> source;
    Vec origin;
    Vec aligned;
    float range,energy;
    RE::NiColor color;
    bool reflect;
    unsigned revision;
    Options cfg;
};
struct Reflection {
    RE::NiPointer<RE::ShadowSceneNode> scene;
    RE::NiPointer<RE::NiPointLight> point;
    RE::NiPointer<RE::BSLight> lamp;
    uint32_t body=0;
    unsigned failed=~0u;
    ULONGLONG stamp=0;
    void clear(){
        if(lamp){point->dimmer=0;scene->RemoveLight(lamp);}
        lamp.reset();point.reset();scene.reset();
    }
    bool show(const Sample& s,Vec pos,float energy,float radius,uint32_t hit,int smooth){
        if(failed==s.revision)return false;
        auto now=GetTickCount64();
        if(lamp && (scene.get()!=s.scene.get() || body!=hit ||
            point->world.translate.GetSquaredDistance(pos)>metre*metre*.25f)) clear();
        bool create=!lamp;
        if(create){
            scene=s.scene;
            point.reset(RE::NiPointLight::Create());
            if(!point){clear();failed=s.revision;return false;}
        }else if(smooth){
            float a=1.f-std::exp(-float(now-stamp)/smooth);
            pos=point->world.translate+(pos-point->world.translate)*a;
        }
        stamp=now;body=hit;
        point->local.translate=point->world.translate=pos;
        point->modelBound.center={0,0,0};
        point->worldBound.center=pos;
        point->modelBound.fRadius=point->worldBound.fRadius=radius;
        point->SetRadius(radius);
        point->diff=s.color;
        point->radialConstant=0;point->radialScalar=1;point->radialExponent=1;
        point->dimmer=energy;
        if(create){
            // OG 1.10.163 AddLightWithBool (0x280F280) sets field00 only.
            // Replicate point defaults, request shadows at +1 (0x280F3BB).
            RE::LIGHT_CREATE_PARAMS params{};
            params.field00=params.createShadow=params.field03=params.field04=params.field05=true;
            params.field08=params.angularExponent=1.f;
            params.field10=5.f;params.field14=.05f;params.field18=128.f;
            params.specular=false;params.godrayIntensity=1.f;
            params.godrayNearClip=-1.f;params.godrayGridResolution=1;
            params.shape=static_cast<uint32_t>(RE::BSLight::Shape::kPoint);
            lamp.reset(scene->AddLight(point.get(),params));
            if(!lamp || !lamp->IsShadowLight()){
                clear();failed=s.revision;return false;
            }
        }else scene->UpdateQueuedLight(lamp.get());
        return true;
    }
};
Reflection reflection;
bool pendingPick=false,hadPick=false;
ULONGLONG nextPick=0;
float attenuation=1,hitMetres=-1;
RE::NiPointer<RE::NiPointLight> sampled;
std::string bounceState;
void resetPick(){
    sampled.reset();hitMetres=-1;attenuation=1;bounceState.clear();
}
void retireSceneLights();
void clearScene(){
    {
        std::scoped_lock lock(gate);
        ++generation;compareOriginal=false;hadPick=false;pendingPick=false;
        resetPick();statusTime=0;
    }
    retireSceneLights();
    reflection.clear();
}
void pick(Sample s){
    {
        std::scoped_lock lock(gate);
        if(s.revision!=generation || !hadPick){pendingPick=false;return;}
    }
    auto* player=RE::PlayerCharacter::GetSingleton();
    auto* cam=RE::PlayerCamera::GetSingleton();
    auto* cell=player?player->GetParentCell():nullptr;
    auto& o=s.cfg;
    float d=-1;
    Vec pos{};
    uint32_t body=0;
    if(cell && cam && cam->cameraRoot){
        Vec dir=s.aligned.SqrLength()>0?s.aligned:cam->cameraRoot->world.rotate*Vec{0,1,0};
        RE::bhkPickData ray;
        Vec start=s.origin;
        for(int pass=0;pass<3;pass++){
            Vec end=s.origin+dir*s.range;
            ray.SetStartEnd(start,end);
            auto* node=cell->Pick(ray);
            if(!ray.HasHit())break;
            Vec hit=start+(end-start)*ray.GetHitFraction();
            if(node && RE::TESObjectREFR::FindReferenceFor3D(node)==player){
                start=hit+dir*6.f;ray.Reset();continue;
            }
            d=std::sqrt(hit.GetSquaredDistance(s.origin))/metre;
            pos=hit-dir*std::min(8.f,d*metre*.5f);
            body=ray.result.hitBodyInfo.bodyId.m_value;
            break;
        }
    }
    float dim=1;
    if(o.iMode==0 && o.bNear && d>=0){
        float f=std::clamp(d/(o.iNear*.1f),0.f,1.f);
        dim=std::lerp(o.iRetain*.01f,1.f,f*f*(3-2*f));
    }
    {
        std::scoped_lock lock(gate);
        pendingPick=false;
        if(s.revision!=generation || !hadPick){resetPick();return;}
        if(sampled.get()==s.source.get() && dim>attenuation)
            dim=std::lerp(attenuation,dim,1.f-std::exp(-12.f/o.iRate));
        sampled=s.source;attenuation=dim;hitMetres=d;
    }
    bool indoor=o.iMode==3;
    float limit=std::min(indoor?15.f:float(o.iReach),s.range/metre);
    std::string state;
    if(!s.reflect || d<=0 || d>=limit || s.energy<=0){
        reflection.clear();
        if(s.reflect)state=d<=0?"无落点":"超距或灯灭";
    }else{
        float fade=std::min(1.f,2.f*(1.f-d/limit));
        float energy=s.energy*dim*(indoor?.08f:o.iBounce*.01f)*fade*fade*(3-2*fade);
        bool ok=reflection.show(s,pos,energy,metre*(indoor?3.f:o.iSpread*.1f),body,indoor?120:o.iSmooth);
        state=ok?"反弹中":"无法创建阴影反弹灯";
        if(!ok && bounceState!=state){
            REX::ERROR("Cannot create shadowed reflection; indirect light unavailable");
            notify(state);
        }
    }
    std::scoped_lock lock(gate);
    if(o.bLog && state!=bounceState) REX::INFO("Reflection {} at {:.1f}m",state,d);
    bounceState=state;
}

// OG 1.10.163, ShadowSceneNode::AddLight (0x280F330). +01 selects
// shadow casting, +08 is full cone angle in radians (0x280F62C..F6D9),
// +14 is bias (0x280F466), +58 holds a retained projection (0x280F5B2).
// Never switch a BSLight vtable or move an engine light between scene lists.
struct Emitter {
    RE::NiPointer<RE::NiPointLight> point;
    RE::NiPointer<RE::BSLight> lamp;
    bool casts=false;
    int side=0;
};
struct ShadowRig {
    RE::NiPointer<RE::ShadowSceneNode> scene;
    RE::NiPointer<RE::BSLight> originalLamp;
    Emitter lights[3];
    int count=0;
    bool ready=false,failed=false,retired=false;
    void detach(){
        for(auto& e:lights){
            if(e.lamp){e.point->dimmer=0;scene->RemoveLight(e.lamp);e.lamp.reset();}
            e.point.reset();
        }
    }
    bool create(Emitter& e,RE::NiPointLight& src){
        auto& w=*originalLamp;
        e.point.reset(RE::NiPointLight::Create());
        if(!e.point)return false;
        auto& p=*e.point;
        p.local=p.world=src.world;
        p.modelBound=src.modelBound;p.worldBound=src.worldBound;
        p.SetRadius(src.GetRadius());p.diff=src.diff;p.dimmer=0;
        p.radialConstant=src.radialConstant;p.radialScalar=src.radialScalar;
        p.radialExponent=src.radialExponent;
        RE::LIGHT_CREATE_PARAMS a{};
        a.field00=true;a.createShadow=e.casts;
        a.field02=w.portalStrict;a.field03=w.field175;a.field04=w.affectWater;a.field05=w.field177;
        a.field08=2.f*std::acos(w.cone.cosineCutoff);
        a.angularExponent=w.cone.exponent;
        a.field10=5.f;a.field14=w.IsShadowLight()?
            static_cast<RE::BSShadowLight&>(w).shadowDepthBias:.05f;
        a.field18=src.GetRadius();a.godrayNearClip=-1.f;a.godrayGridResolution=1;
        a.specular=w.specular;a.attenuationOnly=w.attenuationOnly;
        a.zeroRoughness=w.zeroRoughness;a.suppressRim=w.suppressRim;
        a.projectedTexture=w.projectedTexture;a.shape=w.shape;
        e.lamp.reset(scene->AddLight(&p,a));
        return e.lamp && e.lamp->IsShadowLight()==e.casts && e.lamp->GetShape()==w.GetShape();
    }
};
using Rig=std::shared_ptr<ShadowRig>;
void retire(Rig& rig){
    if(!rig)return;
    rig->retired=true;
    for(auto& e:rig->lights)if(e.point)e.point->dimmer=0;
    F4SE::GetTaskInterface()->AddTask([old=std::move(rig)]{old->detach();});
}
void prepare(Rig& rig,RE::ShadowSceneNode* scene,RE::BSLight* originalLight){
    rig=std::make_shared<ShadowRig>();
    rig->scene.reset(scene);rig->originalLamp.reset(originalLight);
    bool shadow=originalLight->IsShadowLight();
    auto add=[&](bool casts,int side){auto& e=rig->lights[rig->count++];e.casts=casts;e.side=side;};
    if(options.iShadow!=3){
        if(!shadow && options.iDepth>0)add(true,0);
        if(options.iShadow==2 && options.iSoftShadow && options.iWidth && options.iDepth){
            add(true,-1);add(true,1);
        }
    }
    if(shadow && (options.iShadow==3 || options.iDepth<100 || options.bLimitShadow))add(false,0);
    if(!rig->count){rig->ready=true;return;}
    F4SE::GetTaskInterface()->AddTask([r=rig,version=generation]{
        std::scoped_lock lock(gate);
        if(r->retired || version!=generation)return;
        auto* src=netimmerse_cast<RE::NiPointLight*>(r->originalLamp->GetSourceLight());
        for(int i=0;i<r->count;++i){
            if(!src || !r->create(r->lights[i],*src)){
                r->failed=true;
                REX::ERROR("Player shadow sample {} creation failed, unable to apply shadow override",i);
                notify("手电阴影采样创建失败，阴影调整未生效");
                r->detach();return;
            }
        }
        r->ready=true;
    });
}
float distribute(ShadowRig& rig,RE::NiPointLight& src,float energy,float depth){
    if(!rig.ready)return 1.f;
    auto& w=*rig.originalLamp;
    float sideWeight=options.iShadow==2 && options.iWidth?depth*options.iSoftShadow/300.f:0.f;
    float center=depth-2*sideWeight;
    for(int i=0;i<rig.count;i++){
        auto& e=rig.lights[i];auto& p=*e.point;
        auto shift=src.world.rotate*Vec{0,-float(e.side)*options.iWidth*.005f*metre,0};
        p.world=src.world;p.world.translate=src.world.translate+shift;p.local=p.world;
        p.modelBound=src.modelBound;p.worldBound=src.worldBound;
        p.worldBound.center=src.worldBound.center+shift;
        p.SetRadius(src.GetRadius());p.diff=src.diff;p.amb=src.amb;
        p.radialConstant=src.radialConstant;p.radialScalar=src.radialScalar;p.radialExponent=src.radialExponent;
        e.lamp->rotation=w.rotation;e.lamp->cone=w.cone;
        if(e.casts && options.bBias)
            static_cast<RE::BSShadowLight*>(e.lamp.get())->shadowDepthBias=options.iBias*.001f;
        p.dimmer=energy*(e.side?sideWeight:e.casts?center:1.f-depth);
    }
    return w.IsShadowLight()?center:1.f-depth;
}

// Access under gate. Physics and player aim queries run only in the game task.
struct AimSample {
    unsigned revision{};
    int view{}, result{};
    ULONGLONG time{};
    Vec target{};
    float depth{};
};
AimSample focus;
bool aimPending=false;
int aimView(RE::PlayerCamera* cam){
    if(!cam || !cam->cameraRoot || !cam->currentState)return 0;
    auto* state=cam->currentState.get();
    if(state==cam->GetState(RE::CameraState::k3rdPerson).get())return 3;
    if(state==cam->GetState(RE::CameraState::kFirstPerson).get() ||
       state==cam->GetState(RE::CameraState::kIronSights).get())return 1;
    return 0;
}
void requestFocus(int view){
    const auto now=GetTickCount64();
    if(aimPending || (focus.revision==generation && focus.view==view && now-focus.time<8))return;
    aimPending=true;
    F4SE::GetTaskInterface()->AddTask([view,rev=generation,mode=options.iAlign]{
        AimSample next{rev,view};
        auto* cam=RE::PlayerCamera::GetSingleton();
        auto* player=RE::PlayerCharacter::GetSingleton();
        auto* cell=player?player->GetParentCell():nullptr;
        if(view==aimView(cam) && cell){
            if(mode==3){
                // OG 1.10.163 PlayerCharacter +0x720 (CommonLibF4 bulletAutoAim)
                // is a world point used by the game's shot direction calculation.
                if(player->weaponState==RE::WEAPON_STATE::kDrawn){
                    next.target=player->bulletAutoAim;
                    const Vec delta=next.target-cam->cameraRoot->world.translate;
                    next.result=std::isfinite(delta.SqrLength()) && next.target.SqrLength()>0 &&
                        delta.Dot(cam->cameraRoot->world.rotate*Vec{0,1,0})>0 ? 1 : -1;
                }
            }else{
                const auto& camera=cam->cameraRoot->world;
                const Vec eye=camera.translate, dir=camera.rotate*Vec{0,1,0};
                // Ignore the stretch between an over-shoulder camera and the player.
                Vec start=eye+dir*std::max(0.f,(player->GetPosition()-eye).Dot(dir));
                const Vec end=start+dir*(200.f*metre);
                next.result=1;
                for(int i=0;i<4;++i){
                    RE::bhkPickData ray;
                    ray.SetStartEnd(start,end);
                    auto* node=cell->Pick(ray);
                    if(!ray.HasHit())break;
                    Vec hit=start+(end-start)*ray.GetHitFraction();
                    if(node && RE::TESObjectREFR::FindReferenceFor3D(node)==player){
                        start=hit+dir*6.f;
                        if(i==3)next.result=-4;
                        continue;
                    }
                    next.depth=(hit-eye).Dot(dir);
                    break;
                }
            }
        }else next.result=-5;
        std::scoped_lock lock(gate);
        aimPending=false;
        if(rev!=generation)return;
        next.time=GetTickCount64();
        focus=next;
    });
}
struct Aim {
    using Matrix=RE::NiMatrix3;
    Matrix baseLocal{},baseWorld{},lastLocal{},lastWorld{};
    int view{},error=1;
    ULONGLONG tick{},debugTime{};
    Vec direction{};
    void clear(RE::NiPointLight& p,RE::BSLight& lamp){
        if(!view)return;
        if(p.local.rotate==lastLocal)p.local.rotate=baseLocal;
        if(p.world.rotate==lastWorld)p.world.rotate=p.parent?p.parent->world.rotate*p.local.rotate:baseWorld;
        lamp.InvalidateSpotCone();
        view=0;
    }
    static Vec unit(Vec v){return v*(1.f/std::sqrt(v.SqrLength()));}
    void apply(RE::NiPointLight& p,RE::BSLight& lamp,Kind kind){
        auto& o=options;
        const int allow[]={o.bAlignPip,o.bAlignHead,o.bAlignArmor,o.bAlignGun,0};
        if(!o.bAdvanced || !o.bAlign || !o.iAlign || !allow[int(kind)])return;
        auto* cam=RE::PlayerCamera::GetSingleton();
        const int current=aimView(cam);
        if(!current || !(current==3?o.bAlignThird:o.bAlignFirst)){
            clear(p,lamp);return;
        }
        auto fail=[&](int code,const char* msg){
            clear(p,lamp);
            if(error!=code){
                error=code;
                REX::WARN("Aim mode {} status {} {}",o.iAlign,code,msg);
                notify(msg);
            }
        };
        const auto now=GetTickCount64();
        const auto& camera=cam->cameraRoot->world;
        Vec forward=camera.rotate*Vec{0,1,0},up=camera.rotate*Vec{0,0,1};
        Vec to=forward;
        if(o.iAlign==3 || (o.iAlign==2 && o.bAlignAuto)){
            if(o.iAlign==3 && current!=3){fail(-6,"枪线修正仅支持第三人称");return;}
            requestFocus(current);
            if(focus.revision!=generation || focus.view!=current || now-focus.time>250){
                clear(p,lamp);return;
            }
            switch(focus.result){
            case 1:break;
            case 0:fail(0,"枪线修正等待拔出可用枪械");return;
            case -1:fail(-1,"游戏瞄准点无效，暂停枪线修正");return;
            case -4:fail(-4,"准星检测连续命中玩家自身");return;
            default:fail(-5,"方向修正等待场景或镜头就绪");return;
            }
        }
        if(o.iAlign==3)to=focus.target-p.world.translate;
        if(o.iAlign==2){
            const float depth=o.bAlignAuto?focus.depth:o.iAlignMeters*metre;
            to=camera.translate+forward*(depth>0?depth:p.GetRadius())-p.world.translate;
        }
        if(!(to.Dot(forward)>0)){fail(-7,"目标在灯具后方，暂停方向修正");return;}
        constexpr float step=0.001745329252f;
        Vec dir=unit(to);
        Vec right=unit(dir.Cross(up));
        dir=unit(dir+right*std::tan(o.iAlignYaw*step)+right.Cross(dir)*std::tan(o.iAlignPitch*step));
        if(view==current && o.iAlignMs && now-tick<250 && direction.Dot(dir)>0){
            const float a=1.f-std::exp(-float(now-tick)/o.iAlignMs);
            dir=unit(direction+(dir-direction)*a);
        }
        if(!(dir.Cross(up).SqrLength()>1e-8f)){fail(-8,"手电方向无效，无法构造旋转");return;}
        right=unit(dir.Cross(up));
        up=right.Cross(dir);
        if(!view || p.local.rotate!=lastLocal)baseLocal=p.local.rotate;
        if(!view || p.world.rotate!=lastWorld)baseWorld=p.world.rotate;
        // OG 1.10.163 BSLight::GetLuminanceAtPoint (cone, RVA 0x285C14C)
        // dots (point - source) with NiLight+0x70, the first world column.
        // Camera +Y maps to lamp +X. Keep a right-handed frame and upright roll.
        lastWorld=Matrix{dir.x,dir.y,dir.z,0,-right.x,-right.y,-right.z,0,up.x,up.y,up.z,0};
        lastLocal=p.parent?p.parent->world.rotate.Transpose()*lastWorld:lastWorld;
        p.local.rotate=lastLocal;
        p.world.rotate=lastWorld;
        lamp.InvalidateSpotCone();
        direction=p.world.rotate*Vec{1,0,0};
        if(!view || view!=current)
            REX::INFO("Aim {} view={} mode={} beam vs camera={:.2f} deg yaw={} pitch={} (0.1deg)",
                names[int(kind)],current,o.iAlign,
                std::acos(std::clamp(direction.Dot(forward),-1.f,1.f))/(10*step),o.iAlignYaw,o.iAlignPitch);
        tick=now;view=current;error=1;
        if(o.bAlignDebug && now-debugTime>=1000){
            debugTime=now;
            Vec old=baseWorld*Vec{1,0,0};
            float angle=std::acos(std::clamp(old.Dot(dir),-1.f,1.f))/(10*step);
            auto msg=std::format("方向 {}P 修正 {:.1f}° {}",view,angle,
                o.iAlign==1?std::string("平行"):std::format("目标 {:.1f}米",std::sqrt(to.SqrLength())/metre));
            notify(msg);
            REX::INFO("{} mode={} {}",names[int(kind)],o.iAlign,msg);
        }
    }
};

// OG 1.10.163: UpdateCamerasI (0x28D9F60..0x28DA009) reuses the
// projection camera's cached sides and only updates near/far. Scaling
// the cone alone crops the gobo, revealing the polygonal light volume.
struct BeamProjection {
    RE::NiPointer<RE::NiCamera> camera;
    Field left,right,top,bottom;
    bool missing=false;
    void restore(){
        if(!camera)return;
        auto f=camera->viewFrustum;
        left.restore(f.left);right.restore(f.right);
        top.restore(f.top);bottom.restore(f.bottom);
        camera->SetViewFrustum(f);
        camera.reset();
    }
    void scale(RE::BSShadowFrustumLight& spot,float factor){
        auto* current=spot.shadowMapData?spot.shadowMapData->camera:nullptr;
        if(camera.get()!=current)restore();
        if(!current || current->viewFrustum.ortho){
            if(!missing)REX::ERROR("Player beam has no perspective camera for projected pattern scaling");
            missing=true;
            return;
        }
        missing=false;
        if(!camera)camera.reset(current);
        auto f=current->viewFrustum;
        left.multiply(f.left,factor);right.multiply(f.right,factor);
        top.multiply(f.top,factor);bottom.multiply(f.bottom,factor);
        const auto& old=current->viewFrustum;
        if(f.left!=old.left || f.right!=old.right || f.top!=old.top || f.bottom!=old.bottom)
            current->SetViewFrustum(f);
    }
};

struct State {
    BeamProjection projection;
    int loggedView=-1;
    Aim aim;
    Rig rig;
    Field bias;
    bool unsupported=false;
    float fitted=0;
    RE::NiPointer<RE::NiPointLight> light;
    RE::NiPointer<RE::BSLight> wrapper;
    const Lights* list;
    unsigned revision=generation;
    Kind kind;
    Tuning tuning;
    bool seen=false;
    Field projectionFar;
    bool reported=false;
    RE::BSShadowFrustumLight* frustum() const {
        // OG 1.10.163 ctor 0x28D92BA sets vftable 0x309E548 (ID 67506).
        // Other BSLight subclasses do not have the same projection fields.
        static const auto table=RE::BSShadowFrustumLight::VTABLE[0].address();
        std::uintptr_t actual{};
        std::memcpy(&actual,wrapper.get(),sizeof(actual));
        return actual==table ? static_cast<RE::BSShadowFrustumLight*>(wrapper.get()) : nullptr;
    }
    Field radius,model,world,dimmer,r,g,b,constant,scalar,exponent,angle,edge;

    State(RE::NiPointLight* p,RE::BSLight* lamp,const Lights* owner,Kind type) :
        light(p),wrapper(lamp),list(owner),kind(type),tuning(type)
    {
        if (!tuning.enabled || options.bLog)
            REX::INFO("{} '{}' enabled={} range {:.1f} -> {:.1f}m",
                names[static_cast<int>(kind)],p->GetName().c_str(),tuning.enabled,
                p->GetRadius()/metre,(tuning.enabled?std::max(tuning.reach,p->GetRadius()):p->GetRadius())/metre);
        if (tuning.enabled && (tuning.cone || tuning.edge) && lamp->GetShape()!=RE::BSLight::Shape::kCone)
            REX::ERROR("'{}' lacks cone geometry, beam controls unavailable",p->GetName().c_str());
    }
    void apply(RE::ShadowSceneNode* scene)
    {
        seen=true;
        auto& t=tuning;
        if (!t.enabled) return;
        auto& p=*light;
        auto& lamp=*wrapper;
        if (t.reach>0) {
            radius.capture(p.GetRadius());
            float next=std::max(t.reach,radius.base);
            if (p.GetRadius()!=next) {
                p.SetRadius(next);
                radius.last=next;
                radius.active=true;
                lamp.InvalidateSpotCone();
            }
            if (radius.base<next) {
                model.raise(p.modelBound.fRadius,next);
                world.raise(p.worldBound.fRadius,next);
            }
        }
        // OG 0x321080 feeds the original radius to AddLight. The frustum
        // constructor caches it at +204 (0x28D94AB). UpdateCamerasI uses
        // a positive override before checking NiLight radius (0x28D9FAF).
        auto* spot=frustum();
        const float before=spot?spot->GetFarClipOverride():0.f;
        if(kind==Kind::Pip && spot && t.reach>0){
            auto& clip=spot->GetFarClipOverride();
            if(clip>0 && clip<p.GetRadius()){
                projectionFar.raise(clip,p.GetRadius());
                lamp.InvalidateSpotCone();
            }else if(projectionFar.active && clip==projectionFar.last &&
                     p.GetRadius()<clip){
                projectionFar.set(clip,std::max(projectionFar.base,p.GetRadius()));
                lamp.InvalidateSpotCone();
            }
        }
        if(!reported && (kind==Kind::Pip || kind==Kind::Armor || options.bLog)){
            reported=true;
            REX::INFO("Lamp {} '{}' radius {:.1f}->{:.1f}m frustum={} farOverride {:.1f}->{:.1f}m brightness x{:.2f} mode={}",
                names[int(kind)],p.GetName().c_str(),(radius.active?radius.base:p.GetRadius())/metre,
                p.GetRadius()/metre,spot!=nullptr,before/metre,
                spot?spot->GetFarClipOverride()/metre:0.f,t.dim?t.brightness:1.f,
                options.bAdvanced?options.iMode:0);
        }
        if(t.fit && fitted!=p.GetRadius()){
            fitted=p.GetRadius();fitCurve(t,fitted/metre);
        }
        float factor=(t.dim?t.brightness:1.f)*(sampled.get()==&p?attenuation:1.f);
        if(t.dim || sampled.get()==&p || rig)dimmer.multiply(p.dimmer,factor);
        else dimmer.restore(p.dimmer);
        bool control=options.bAdvanced && options.iShadow!=0;
        if(control && lamp.GetShape()!=RE::BSLight::Shape::kCone && !unsupported){
            unsupported=true;
            REX::ERROR("Player shadow override requires a cone light");
            notify("当前手电没有圆锥光束，无法调整阴影");
        }
        if (t.tint) {
            r.multiply(p.diff.r,t.rgb.r);
            g.multiply(p.diff.g,t.rgb.g);
            b.multiply(p.diff.b,t.rgb.b);
        }
        if (t.curve) {
            constant.capture(p.radialConstant);
            scalar.capture(p.radialScalar);
            exponent.capture(p.radialExponent);
            constant.set(p.radialConstant,1.f-t.scale);
            scalar.set(p.radialScalar,t.scale);
            exponent.set(p.radialExponent,t.power);
        }
        if (lamp.GetShape()!=RE::BSLight::Shape::kCone) return;
        if (t.cone) {
            // Same wall distance: tan(new half-angle) = size * tan(original).
            auto& cutoff=lamp.cone.cosineCutoff;
            angle.capture(cutoff);
            float c=angle.base;
            if (c>0 && c<1) {
                float next=c/std::sqrt(c*c+t.size*t.size*(1.f-c*c));
                if (cutoff!=next) lamp.InvalidateSpotCone();
                angle.set(cutoff,next);
                if(spot)projection.scale(*spot,t.size);
            } else if (!angle.active) {
                REX::ERROR("Invalid beam cutoff {} for '{}'",c,p.GetName().c_str());
                angle.set(cutoff,c);
            }
        }
        if(t.edge){
            auto& power=lamp.cone.exponent;
            edge.capture(power);
            // A multiplier alone cannot soften a zero-exponent beam.
            edge.set(power,edge.base*t.softness+std::max(0.f,t.softness-1.f));
        }
        auto* cam=RE::PlayerCamera::GetSingleton();
        int view=aimView(cam);
        if(view && view!=loggedView && (kind==Kind::Pip || options.bLog)){
            loggedView=view;
            float screen=0;
            auto& children=cam->cameraRoot->GetChildren();
            if(!children.empty()){
                if(auto* lens=netimmerse_cast<RE::NiCamera*>(children[0].get()))
                    screen=lens->viewFrustum.right-lens->viewFrustum.left;
            }
            auto* map=spot && spot->shadowMapData?spot->shadowMapData->camera:nullptr;
            REX::INFO("Beam {} view={} align={} screenSpan={:.3f} cutoff={:.5f} projectionSpan={:.3f} exponent={:.3f} texture={}",
                names[int(kind)],view,view==1?options.bAlignFirst:options.bAlignThird,screen,
                lamp.cone.cosineCutoff,map?map->viewFrustum.right-map->viewFrustum.left:0.f,
                lamp.cone.exponent,lamp.projectedTexture!=nullptr);
        }
        aim.apply(p,lamp,kind);
        if(!control)return;
        if(!(lamp.cone.cosineCutoff>0 && lamp.cone.cosineCutoff<1)){
            if(!unsupported)REX::ERROR("Invalid cone cutoff for shadow control");
            unsupported=true;retire(rig);return;
        }
        if(rig && rig->scene.get()!=scene)retire(rig);
        if(!rig)prepare(rig,scene,&lamp);
        if(!rig->ready)return;
        if(options.bBias && options.iShadow!=3 && lamp.IsShadowLight()){
            auto& slot=static_cast<RE::BSShadowLight&>(lamp).shadowDepthBias;
            bias.capture(slot);bias.set(slot,options.iBias*.001f);
        }
        float depth=options.iShadow==3?0.f:options.iDepth*.01f;
        if(options.bLimitShadow && sampled.get()==&p){
            float x=hitMetres<0?0.f:std::clamp(5.f*(1.f-hitMetres/options.iShadowDistance),0.f,1.f);
            depth*=x*x*(3-2*x);
        }
        float share=distribute(*rig,p,p.dimmer,depth);
        if(share!=1.f)dimmer.set(p.dimmer,p.dimmer*share);

    }
    void restore()
    {
        auto& p=*light;
        projection.restore();
        aim.clear(p,*wrapper);
        retire(rig);
        if(bias.active)bias.restore(static_cast<RE::BSShadowLight&>(*wrapper).shadowDepthBias);
        if(projectionFar.active){
            if(auto* spot=frustum())projectionFar.restore(spot->GetFarClipOverride());
            wrapper->InvalidateSpotCone();
        }
        if (radius.active && p.GetRadius()==radius.last) p.SetRadius(radius.base);
        model.restore(p.modelBound.fRadius);
        world.restore(p.worldBound.fRadius);
        dimmer.restore(p.dimmer);
        r.restore(p.diff.r);
        g.restore(p.diff.g);
        b.restore(p.diff.b);
        constant.restore(p.radialConstant);
        scalar.restore(p.radialScalar);
        exponent.restore(p.radialExponent);
        if (wrapper->GetShape()==RE::BSLight::Shape::kCone) {
            if (radius.active || angle.active) wrapper->InvalidateSpotCone();
            angle.restore(wrapper->cone.cosineCutoff);
            edge.restore(wrapper->cone.exponent);
        }
    }
};

void schedule(RE::ShadowSceneNode* scene,std::vector<State>& changed){
    auto now=GetTickCount64();
    State* primary=nullptr;
    for(auto& s:changed){
        if(!s.tuning.enabled)continue;
        if(!primary || s.kind==Kind::Gun)primary=&s;
    }
    auto& o=options;
    bool reflect=false;
    if(primary && o.bAdvanced && (o.iMode==3 || (o.iMode==0 && o.bBounce))){
        bool allowed[]={bool(o.bReflectPip),bool(o.bReflectHead),bool(o.bReflectArmor),bool(o.bReflectGun),false};
        reflect=allowed[int(primary->kind)];
    }
    bool needed=primary && (reflect || (o.bAdvanced && o.bLimitShadow && (o.iShadow==1 || o.iShadow==2)) || (o.bAdvanced && o.iMode==0 && o.bNear));
    if(!needed && hadPick){
        hadPick=false;resetPick();
        F4SE::GetTaskInterface()->AddTask([]{reflection.clear();});
    }
    if(changed.empty()){statusTime=0;return;}
    auto& s=primary?*primary:changed.front();
    auto& t=s.tuning;
    auto& p=*s.light;
    if(needed && !pendingPick && now>=nextPick){
        nextPick=now+1000/o.iRate;
        pendingPick=hadPick=true;
        Sample data{RE::NiPointer<RE::ShadowSceneNode>(scene),s.light,p.world.translate,s.aim.view?s.aim.direction:Vec{0,0,0},p.GetRadius(),
            s.dimmer.active?s.dimmer.base*(t.dim?t.brightness:1.f):p.dimmer,p.diff,reflect,generation,o};
        F4SE::GetTaskInterface()->AddTask([data]{pick(data);});
    }
    if(statusTime && now-statusTime<200)return;
    statusTime=now;
    const char* labels[]={"哔哔小子","头灯","动力甲","枪灯","未分类"};
    activeGroup=!primary?-1:t.ownBright?int(s.kind)+1:0;
    float factor=sampled.get()==&p?attenuation:1.f;
    auto detail=needed?(hitMetres>=0?std::format(" 落点{:.1f}米 {}",hitMetres,bounceState):" 无落点"):"";
    if(primary && o.bAdvanced && o.iShadow){
        const char* labelsShadow[]={"继承","开启","柔化","关闭"};
        detail+=" 阴影";
        detail+=s.unsupported?"不支持":s.rig && s.rig->failed?"失败":s.rig && s.rig->ready?labelsShadow[o.iShadow]:"准备中";
    }
    statusText=std::format("1.5.0 {} {} {:.0f}→{:.0f}米 亮度{:.0f}%{}",
        labels[int(s.kind)],!primary?"排除":!o.bAdvanced?"基础":session.label(o.iMode)+(t.ownBright?" 分类":""),
        (s.radius.active?s.radius.base:p.GetRadius())/metre,p.GetRadius()/metre,
        100.f*factor*(t.dim?t.brightness:1.f),detail);
}

std::vector<State> activeLights;
void retireSceneLights(){
    std::scoped_lock lock(gate);
    for(auto& state:activeLights)state.restore();
    activeLights.clear();
}
void adjust(RE::ShadowSceneNode* scene,Lights& lights)
{
    auto& changed=activeLights;
    std::scoped_lock guard(gate);
    std::erase_if(changed,[](State& s){
        if (s.revision==generation && options.bEnabled && !compareOriginal) return false;
        s.restore();
        return true;
    });
    if (!options.bEnabled || compareOriginal) {schedule(scene,changed);return;}
    for (auto& s:changed) if (s.list==&lights) s.seen=false;
    Equipment gear(RE::PlayerCharacter::GetSingleton());
    for (auto& wrapper:lights) {
        if (!wrapper) continue;
        auto* src=wrapper->GetSourceLight();
        const auto* tag=gear.identify(*wrapper,src);
        auto it=std::find_if(changed.begin(),changed.end(),[src](auto& s){return s.light.get()==src;});
        if (it!=changed.end() && (!tag || it->wrapper.get()!=wrapper.get())) {
            it->restore();
            changed.erase(it);
            it=changed.end();
        }
        if (!tag) continue;
        if (it!=changed.end()) {
            it->list=&lights;
            it->apply(scene);
            continue;
        }
        auto* p=netimmerse_cast<RE::NiPointLight*>(src);
        if (!p || !(p->GetRadius()>0)) {
            static const RE::NiLight* lastError=nullptr;
            if (lastError!=src) REX::ERROR("Unsupported player lamp '{}', radius {}",src->GetName().c_str(),src->GetRadius());
            lastError=src;
            continue;
        }
        auto kind=classify(gear.player,src,tag);
        changed.emplace_back(p,wrapper.get(),&lights,kind).apply(scene);
    }
    std::erase_if(changed,[&](State& s){
        if (s.list!=&lights || s.seen) return false;
        s.restore();
        return true;
    });
    schedule(scene,changed);
}

uint32_t update(RE::ShadowSceneNode* scene,Lights* lights,RE::BSCullingProcess* process)
{
    adjust(scene,*lights);
    return original(scene,lights,process);
}
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Query(const F4SE::QueryInterface* api,F4SE::PluginInfo* info)
{
    *info={F4SE::PluginInfo::kVersion,name,13};
    return supported(api);
}
extern "C" __declspec(dllexport) bool F4SEPlugin_Load(const F4SE::LoadInterface* api)
{
    if (!supported(api)) return false;
    F4SE::Init(api,F4SE::InitInfo{.trampoline=true,.trampolineSize=256,.hook=false});
    original=reinterpret_cast<Update>(REL::Offset(0x2813990).address());
    for (auto site:sites) {
        auto address=REL::Offset(site).address();
        int32_t delta;
        std::memcpy(&delta,reinterpret_cast<void*>(address+1),4);
        if (*reinterpret_cast<unsigned char*>(address)!=0xE8 || address+5+delta!=reinterpret_cast<uintptr_t>(original)) {
            REX::ERROR("Light update call at RVA {:X} differs on this installation. No hooks installed.",site);
            return false;
        }
    }
    if(!F4SE::GetPapyrusInterface() || !F4SE::GetPapyrusInterface()->Register(bind)){
        REX::ERROR("Cannot register PFControls");
        return false;
    }
    if (!F4SE::GetMessagingInterface()->RegisterListener(message)) {
        REX::ERROR("Cannot register PlayerFlashlight settings listener");
        return false;
    }
    for (auto site:sites) REL::GetTrampoline().write_call<5>(REL::Offset(site).address(),update);
    REX::INFO("PlayerFlashlight 1.5.0 installed. MCM: PlayerFlashlight");
    return true;
}
