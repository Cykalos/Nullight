#include "core.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <filesystem>

int checks=0;
void require(bool ok,const char* name){++checks;if(!ok)throw std::runtime_error(name);}
template<class F>void rejects(F fn,const char* name){bool threw=false;try{fn();}catch(const std::exception&){threw=true;}require(threw,name);}
bool near(float a,float b,float tolerance=1e-5f){return std::abs(a-b)<tolerance;}
int main(int argc,char** argv){try{
    {
        nl::Config c;c.top=2;c.right=1;c.bottom=2;c.left=1;c.offset=3;c.reverse=true;
        auto before=nl::physicalZones(c);auto points=nl::physicalPositions(c);
        nl::placePhysicalLed(c,0,{.6f,.4f});auto moved=nl::physicalZones(c);auto positions=nl::physicalPositions(c);
        require(near(positions[0].x,.6f)&&near(positions[0].y,.4f),"free LED physical point");
        require(near((moved[0].left+moved[0].right)/2,.6f)&&near((moved[0].top+moved[0].bottom)/2,.4f),"capture zone follows placed physical LED");
        require(near(moved[0].right-moved[0].left,before[0].right-before[0].left)&&near(moved[0].bottom-moved[0].top,before[0].bottom-before[0].top),"free movement retains zone dimensions");
        for(int i=1;i<c.count();++i)require(points[i].x==positions[i].x&&points[i].y==positions[i].y&&before[i].left==moved[i].left&&before[i].top==moved[i].top,"moving LED preserves other physical LEDs and zones");
        nl::placePhysicalLed(c,0,{0,1});moved=nl::physicalZones(c);require(moved[0].left==0&&moved[0].bottom==1,"placement clamped inside image at corner");
        auto walk=nl::screenWalk(c);size_t count=0;for(auto& group:walk)count+=group.size();require(count==size_t(c.count()),"every free LED occurs in spatial preview");
        auto file=std::filesystem::current_path()/"nullight-test.positions";nl::writePositions(file.wstring(),c.ledPositions);auto loaded=nl::readPositions(file.wstring());std::filesystem::remove(file);require(loaded.size()==c.ledPositions.size()&&loaded[0].x==0&&loaded[0].y==1,"physical position persistence");
        rejects([&]{nl::placePhysicalLed(c,0,{1.1f,0});},"invalid free placement rejected");require(c.ledPositions[0].y==1,"invalid point preserves configuration");
        c={};c.top=3;c.right=c.bottom=c.left=0;c.gamma=2.2f;c.brightness=.6f;c.black=.003f;
        std::vector<nl::Color> current{{nl::srgbToLinear(.7f),0,0},{0,0,0},{0,0,nl::srgbToLinear(.3f)}};
        auto paired=nl::compareColors(current,current,c);require(paired.source[3]==0&&paired.corrected[3]==0&&paired.corrected[4]==0&&paired.corrected[5]==0,"same-image comparison never retains old color in black zone");
        require(paired.source[0]>paired.corrected[0]&&paired.corrected[1]==0&&paired.corrected[2]==0,"gamma correction changes brightness without red hue contamination");
        auto old=current;old[1]={.03f,.02f,0};auto transitions=nl::compareColors(current,old,c);require(transitions.corrected[3]>0&&paired.corrected[3]==0,"transition history is an explicit distinct preview");
        require(c.gamma==2.2f&&c.brightness==.6f,"comparison does not change output settings");
    }
    {
        nl::Config layout;layout.top=2;layout.right=0;layout.bottom=2;layout.left=0;layout.gamma=1;layout.brightness=1;layout.black=0;
        const auto quads=nl::layoutTestFrame(layout,0,false,0);
        require(quads==std::vector<uint8_t>({89,0,0,0,89,0,89,89,0,0,0,89}),"reference pattern quadrants and 35 percent cap");
        for(bool reverse:{false,true})for(int offset=0;offset<4;++offset){layout.reverse=reverse;layout.offset=offset;
            for(int led=0;led<4;++led){require(nl::physicalIndex(nl::zoneIndex(led,layout),layout)==size_t(led),"preview case maps back to physical LED");
                auto frame=nl::layoutTestFrame(layout,led,true,1);for(int i=0;i<12;++i)require(frame[i]==(i/3==led?89:0),"identify only chosen physical LED for all mappings");}}
        auto original=nl::physicalZones(layout);nl::Zone drawn{.2f,.3f,.4f,.5f};nl::setPhysicalZone(layout,2,drawn);auto moved=nl::physicalZones(layout);
        require(moved[2].left==.2f&&moved[2].bottom==.5f,"drag sets chosen physical capture rectangle");
        for(int i:{0,1,3})require(original[i].left==moved[i].left&&original[i].right==moved[i].right&&original[i].top==moved[i].top&&original[i].bottom==moved[i].bottom,"drag preserves other LEDs");
        rejects([&]{nl::setPhysicalZone(layout,2,{.5f,0,.1f,.2f});},"negative drag dimensions rejected");require(nl::physicalZones(layout)[2].left==.2f,"invalid edit leaves prior zone intact");
        rejects([&]{nl::layoutTestFrame(layout,4,true,0);},"invalid identification index rejected");
        auto dark=nl::referenceColor(0,.5f,2),light=nl::referenceColor(1,.5f,2);require(dark.r<light.r&&dark.r==dark.g&&light.g==light.b,"gray reference varies brightness without color cast");
        layout.brightness=.1f;auto dim=nl::layoutTestFrame(layout,1,true,0);require(dim[3]==26,"layout test respects lower user brightness");
    }
    nl::Config c;c.top=2;c.right=1;c.bottom=2;c.left=1;
    auto zones=nl::makeZones(c);require(zones.size()==6,"zone count");
    require(near(zones[0].left,0)&&near(zones[0].right,.5f),"top left");
    require(near(zones[2].right,1)&&near(zones[2].left,.92f),"right edge");
    require(near(zones[3].left,.5f)&&near(zones[4].left,0),"bottom direction");
    require(near(zones[5].left,0)&&near(zones[5].bottom,1),"left direction");
    c.cropX=.1f;c.cropY=.2f;zones=nl::makeZones(c);
    for(const auto& z:zones)require(z.left>=.0999f&&z.right<=.9001f&&z.top>=.1999f&&z.bottom<=.8001f,"crop bounds");
    for(int i=0;i<256;++i)require(near(nl::linearToSrgb(nl::srgbToLinear(i/255.f)),i/255.f),"sRGB round trip");
    require(near(nl::srgbToLinear(.5f),.21404114f),"linear reference");
    require(near(nl::linearToSrgb(.5f),.73535698f),"inverse reference");
    require(near(nl::smoothingAlpha(10,0),1),"no smoothing");
    require(near(nl::smoothingAlpha(0,40),0),"no elapsed time");
    std::vector<nl::Color> a(1),b(1),target(1,nl::Color{1,.5f,.25f});
    nl::smooth(a,target,nl::smoothingAlpha(100,50));for(int i=0;i<10;++i)nl::smooth(b,target,nl::smoothingAlpha(10,50));
    require(near(a[0].r,b[0].r),"time invariant smoothing");
    c={};c.top=2;c.right=0;c.bottom=0;c.left=0;c.brightness=1;c.black=0;
    std::vector<nl::Color> colors{{1,0,0},{0,0,1}};
    require(nl::encode(colors,c)==std::vector<uint8_t>{255,0,0,0,0,255},"RGB encoding");
    c.order="GRB";require(nl::encode(colors,c)==std::vector<uint8_t>{0,255,0,0,0,255},"GRB encoding");
    c.order="RGB";c.offset=1;require(nl::encode(colors,c)==std::vector<uint8_t>{0,0,255,255,0,0},"offset mapping");
    c.top=3;c.offset=0;c.reverse=true;colors={{1,0,0},{0,1,0},{0,0,1}};
    require(nl::encode(colors,c)==std::vector<uint8_t>{255,0,0,0,0,255,0,255,0},"reverse about first LED");
    c.reverse=false;c.brightness=.5f;require(nl::encode(colors,c)[0]==128,"brightness");
    c.gain.r=0;require(nl::encode(colors,c)[0]==0,"white balance gain");
    c={};c.top=1;c.right=0;c.bottom=0;c.left=0;c.black=.01f;colors={{.005f,0,0}};
    require(nl::encode(colors,c)[0]==0,"black threshold");
    colors={{std::numeric_limits<float>::quiet_NaN(),0,0}};require(nl::encode(colors,c)[0]==0,"nonfinite color rejected");
    std::vector<uint8_t> rgb{255,0,64};
    require(nl::adalightPacket(rgb)==std::vector<uint8_t>{65,100,97,0,0,0x55,255,0,64},"Adalight golden packet");
    std::vector<uint8_t> big(300*3);auto ada=nl::adalightPacket(big);
    require(ada[3]==1&&ada[4]==43&&ada[5]==(1^43^0x55),"Adalight count minus one, big endian checksum");
    auto ddp=nl::ddpPackets(rgb,7);
    require(ddp.size()==1&&ddp[0]==std::vector<uint8_t>{0x41,7,0x0B,1,0,0,0,0,0,3,255,0,64},"DDP golden packet");
    for(int count:{1,480,481,960,961,4096}){
        std::vector<uint8_t> data(size_t(count)*3);for(size_t i=0;i<data.size();++i)data[i]=uint8_t(i);
        auto packets=nl::ddpPackets(data,15);std::vector<uint8_t> joined;
        for(size_t i=0;i<packets.size();++i){auto& p=packets[i];
            require(p.size()<=1450,"DDP MTU");require((p[0]&1)==(i+1==packets.size()?1:0),"DDP last PUSH only");
            require(p[1]==uint8_t((14+i)%15+1),"DDP sequence per packet with wrap");
            const size_t off=(size_t(p[4])<<24)|(size_t(p[5])<<16)|(size_t(p[6])<<8)|p[7];
            require(off==joined.size(),"DDP byte offset");require(((size_t(p[8])<<8)|p[9])==p.size()-10,"DDP length");
            joined.insert(joined.end(),p.begin()+10,p.end());
        }require(joined==data,"DDP reassembled payload");
    }
    require(std::abs(nl::serialMaxFps(188,115200)-20.2105263)<.0001,"USB wire limit 8N1");
    rejects([]{nl::Config invalid;invalid.top=-1;invalid.validate();},"negative LED count");
    rejects([]{nl::Config invalid;invalid.top=4096;invalid.validate();},"LED count cap");
    rejects([]{nl::Config invalid;invalid.depth=std::numeric_limits<float>::quiet_NaN();invalid.validate();},"NaN rejected");
    rejects([]{nl::Config invalid;invalid.order="RRG";invalid.validate();},"invalid channel permutation");
    rejects([]{nl::Config invalid;invalid.offset=invalid.count();invalid.validate();},"offset bounds");
    rejects([]{nl::Config invalid;invalid.protocol=2;invalid.serial=L"COM3garbage";invalid.validate();},"serial path validation");
    rejects([]{nl::Config invalid;invalid.top=invalid.left=invalid.right=invalid.bottom=0;invalid.validate();},"empty layout");
    rejects([]{nl::adalightPacket({});},"empty Adalight");rejects([]{nl::ddpPackets({},1);},"empty DDP");
    c={};c.top=27;c.right=17;c.bottom=25;c.left=17;c.verticalDepth=.05f;
    require(c.count()==86,"User Hyperion LED total");
    require(nl::startOffset(c,2,0)==68,"bottom left start independent of traversal");
    require(nl::startOffset(c,2,1)==44,"bottom right start");
    require(nl::startOffset(c,0,0)==0&&nl::startOffset(c,0,1)==26,"top endpoints");
    require(nl::startOffset(c,1,0)==27&&nl::startOffset(c,1,1)==43,"right endpoints");
    require(nl::startOffset(c,3,0)==85&&nl::startOffset(c,3,1)==69,"left endpoints");
    c.offset=68;c.reverse=true;auto physical=nl::physicalZones(c);
    require(near(physical[0].left,0)&&near(physical[0].bottom,1),"first LED bottom left");
    require(near(physical[1].left,.04f)&&near(physical[1].right,.08f),"second physical LED right of first");
    require(near(physical[25].right,1)&&near(physical[25].bottom,1),"next edge right from bottom");
    for(int offset=0;offset<86;++offset)for(bool reverse:{false,true}){
        c.offset=offset;c.reverse=reverse;std::vector<bool> visited(86);
        for(size_t i=0;i<86;++i){const auto index=nl::zoneIndex(i,c);require(index<86&&!visited[index],"mapping is bijective for every start and direction");visited[index]=true;}
    }
    c.offset=68;c.reverse=true;
    rejects([&]{nl::startOffset(c,2,1.1f);},"start position out of range");
    rejects([&]{auto zero=c;zero.top=0;zero.offset=0;nl::startOffset(zero,0,0);},"cannot start on an empty edge");
    if(argc>1){
        auto imported=nl::readZones(std::filesystem::path(argv[1]).wstring());require(imported.size()==86,"import actual Hyperion zones");
        c.customZones.assign(86,{});for(size_t i=0;i<86;++i)c.customZones[nl::zoneIndex(i,c)]=imported[i];
        auto mapped=nl::physicalZones(c);
        for(size_t i=0;i<86;++i)require(near(mapped[i].left,imported[i].left)&&near(mapped[i].top,imported[i].top)&&near(mapped[i].right,imported[i].right)&&near(mapped[i].bottom,imported[i].bottom),"exact imported physical zone order");
        auto roundtrip=std::filesystem::current_path()/"nullight-test-roundtrip.zones";
        nl::writeZones(roundtrip.wstring(),c.customZones);auto readback=nl::readZones(roundtrip.wstring());std::filesystem::remove(roundtrip);
        for(size_t i=0;i<86;++i)require(near(readback[i].left,c.customZones[i].left)&&near(readback[i].bottom,c.customZones[i].bottom),"zone serialization round trip");
        rejects([&]{auto invalid=c;invalid.customZones[0].right=invalid.customZones[0].left;invalid.validate();},"zero area custom zone");
        rejects([&]{auto invalid=c;invalid.customZones.pop_back();invalid.validate();},"custom zone count mismatch");
        const auto before=c;nl::resizeCaptureDepth(c,.02f,.015f);
        require(c.count()==86&&c.customZones.size()==86&&c.offset==before.offset&&c.reverse==before.reverse,"depth preserves imported count and wiring");
        for(size_t i=0;i<86;++i){const auto old=before.customZones[i],z=c.customZones[i];
            if(i<27||i>=44&&i<69){require(near(z.left,old.left)&&near(z.right,old.right),"depth preserves horizontal LED positions");require(near(z.bottom-z.top,.02f),"horizontal depth set precisely");require(i<27?near(z.top,old.top):near(z.bottom,old.bottom),"horizontal edge anchor preserved");}
            else{require(near(z.top,old.top)&&near(z.bottom,old.bottom),"depth preserves vertical LED positions");require(near(z.right-z.left,.015f),"vertical depth set precisely");require(i<44?near(z.right,old.right):near(z.left,old.left),"vertical edge anchor preserved");}
        }
        auto mappedThin=nl::physicalZones(c);require(near(mappedThin[0].left,0)&&near(mappedThin[0].right,.04f)&&near(mappedThin[0].top,.98f),"first physical LED keeps its location after thinning");
        rejects([&]{nl::resizeCaptureDepth(c,0,.02f);},"zero depth rejected");require(near(c.depth,.02f),"invalid depth leaves config unchanged");
        nl::resizeCaptureDepth(c,.04f,.03f);require(near(c.customZones[0].bottom-c.customZones[0].top,.04f),"repeated depth uses absolute dimensions");
        auto inset=c;inset.customZones[0]={.2f,.1f,.3f,.18f};nl::resizeCaptureDepth(inset,.02f,.02f);
        require(near(inset.customZones[0].top,.1f)&&near(inset.customZones[0].bottom,.12f)&&near(inset.customZones[0].left,.2f),"custom inset anchors preserved");
    }
    c={};c.top=1;c.right=c.bottom=c.left=0;c.brightness=1;c.saturation=0;colors={{.4f,.1f,.8f}};
    auto gray=nl::encode(colors,c);require(gray[0]==gray[1]&&gray[1]==gray[2],"zero saturation is neutral gray");
    c.saturation=1;c.channelGamma={2,1,1};auto adjusted=nl::encode(colors,c);c.channelGamma={1,1,1};auto neutral=nl::encode(colors,c);
    require(adjusted[0]<neutral[0]&&adjusted[1]==neutral[1]&&adjusted[2]==neutral[2],"red gamma affects red only");
    {
        nl::Config calibration;calibration.top=1;calibration.right=calibration.bottom=calibration.left=0;calibration.brightness=1;calibration.gamma=1;calibration.black=0;calibration.whiteCompensation=1;
        auto encodeOne=[&](nl::Color value){return nl::encode(std::vector<nl::Color>{value},calibration);};
        require(encodeOne({1,1,1})==std::vector<uint8_t>({85,85,85}),"white compensation reduces neutral drive to one third");
        require(encodeOne({1,0,0})==std::vector<uint8_t>({255,0,0}),"compensation preserves pure red");
        require(encodeOne({0,1,0})==std::vector<uint8_t>({0,255,0}),"compensation preserves pure green");
        require(encodeOne({0,0,1})==std::vector<uint8_t>({0,0,255}),"compensation preserves pure blue");
        require(encodeOne({1,1,0})==std::vector<uint8_t>({128,128,0}),"compensation attenuates secondary mixture");
        int previous=-1;
        for(int level=0;level<=255;++level){float value=nl::srgbToLinear(level/255.f);auto bytes=encodeOne({value,value,value});require(bytes[0]==bytes[1]&&bytes[1]==bytes[2],"neutral ramp keeps balanced channels");require(bytes[0]>=previous,"compensated neutral ramp monotonic");previous=bytes[0];}
        // Independent integer eight-vertex interpolation, including the reference
        // quantization order. Floating interpolation may differ by a few codes.
        for(int r=0;r<=255;r+=17)for(int g=0;g<=255;g+=17)for(int blueValue=0;blueValue<=255;blueValue+=17){
            int expected[3]{};int input[]{r,g,blueValue};
            for(int vertex=0;vertex<8;++vertex){int product=1,bits=0;for(int channel=0;channel<3;++channel){bool on=(vertex&(1<<channel))!=0;product*=on?input[channel]:255-input[channel];bits+=on;}
                int weight=product/65025;int factor=bits==3?85:bits==2?128:255;
                for(int channel=0;channel<3;++channel)if(vertex&(1<<channel))expected[channel]+=factor*weight/255;
            }
            auto actual=encodeOne({nl::srgbToLinear(r/255.f),nl::srgbToLinear(g/255.f),nl::srgbToLinear(blueValue/255.f)});
            for(int channel=0;channel<3;++channel)require(std::abs(int(actual[channel])-expected[channel])<=6,"compensation agrees with independent integer cube reference");
        }
        calibration.whiteCompensation=0;require(encodeOne({1,1,1})==std::vector<uint8_t>({255,255,255}),"zero compensation preserves legacy white");
        calibration.whiteCompensation=1;auto comparison=nl::compareColors(std::vector<nl::Color>{{1,1,1}},std::vector<nl::Color>{{1,1,1}},calibration);
        require(comparison.source==std::vector<uint8_t>({255,255,255})&&comparison.corrected==std::vector<uint8_t>({85,85,85}),"preview raw is unaffected by white compensation");
        calibration.top=3;auto distinct=nl::encode(std::vector<nl::Color>{{1,0,0},{.1f,0,0},{0,0,1}},calibration);
        require(distinct[0]>distinct[3]&&distinct[5]==0&&distinct[8]>0,"independent LED intensity and color survive compensation");
        rejects([]{nl::Config invalid;invalid.whiteCompensation=1.1f;invalid.validate();},"invalid white compensation");
        rejects([]{nl::Config invalid;invalid.whiteCompensation=std::numeric_limits<float>::quiet_NaN();invalid.validate();},"NaN white compensation");
    }
    rejects([]{nl::Config invalid;invalid.saturation=4;invalid.validate();},"invalid saturation");
    rejects([]{nl::Config invalid;invalid.channelGamma.g=0;invalid.validate();},"invalid channel gamma");
    {
        nl::Config device;device.top=1;device.left=device.right=device.bottom=0;device.brightness=.65f;device.black=0;
        const std::vector<nl::Color> desktop{{nl::srgbToLinear(194/255.f),nl::srgbToLinear(71/255.f),nl::srgbToLinear(82/255.f)}};
        const auto gammaOne=nl::encode(desktop,device);
        device.gamma=2.2f;const auto corrected=nl::encode(desktop,device);
        require(gammaOne==std::vector<uint8_t>{126,46,53},"desktop RGB sample gamma 1 command");
        require(corrected==std::vector<uint8_t>{91,10,14},"desktop RGB sample gamma 2.2 command");
        const auto oldEstimate=nl::estimateLedSrgb({gammaOne[0]/255.f,gammaOne[1]/255.f,gammaOne[2]/255.f});
        const auto newEstimate=nl::estimateLedSrgb({corrected[0]/255.f,corrected[1]/255.f,corrected[2]/255.f});
        require(newEstimate.g/newEstimate.r<oldEstimate.g/oldEstimate.r&&newEstimate.b/newEstimate.r<oldEstimate.b/oldEstimate.r,"gamma reduces washed red in linear PWM preview model");
        const auto ends=nl::estimateLedSrgb({0,1,.5f});require(ends.r==0&&ends.g==1&&near(ends.b,.73535698f),"estimated LED preview uses display transfer exactly once");
        device.gamma=1;const auto unchanged=nl::encode(desktop,device);require(unchanged==gammaOne,"preview model does not mutate device output");
    }
    {
        nl::Config contrastConfig;contrastConfig.contrastStrength=1;
        const std::vector<nl::Color> sky{{0,.01f,0},{0,.02f,0},{0,.035f,0},{0,.06f,0},{1,1,1},{0,0,0}};
        nl::NaturalContrast natural;auto enhanced=sky;natural.apply(enhanced,contrastConfig,16);
        require(enhanced[0].g<sky[0].g&&enhanced[3].g>sky[3].g,"night sky: dark green darker and light green brighter");
        require(enhanced[3].g/enhanced[0].g>sky[3].g/sky[0].g,"night sky contrast increased across LED zones");
        for(size_t i=0;i<4;++i){require(enhanced[i].r==0&&enhanced[i].b==0,"green hue remains green");require(enhanced[i].g>=sky[i].g*.69999f&&enhanced[i].g<=sky[i].g*1.30001f,"contrast correction bounded at 30 percent");if(i)require(enhanced[i].g>enhanced[i-1].g,"luminance ranking preserved");}
        require(enhanced[4].r==1&&enhanced[4].g==1&&enhanced[4].b==1,"moon white does not clip or change hue");
        require(enhanced[5].r==0&&enhanced[5].g==0&&enhanced[5].b==0,"true black stays black");
        nl::NaturalContrast gentle;auto moderate=sky;contrastConfig.contrastStrength=.4f;gentle.apply(moderate,contrastConfig,16);
        for(size_t i=0;i<4;++i)require(std::abs(moderate[i].g-sky[i].g)<std::abs(enhanced[i].g-sky[i].g),"40 percent preset is gentler than maximum contrast");
        nl::NaturalContrast disabled;auto bypass=sky;contrastConfig.contrastStrength=0;disabled.apply(bypass,contrastConfig,16);
        for(size_t i=0;i<sky.size();++i)require(bypass[i].r==sky[i].r&&bypass[i].g==sky[i].g&&bypass[i].b==sky[i].b,"zero strength exact bypass");
        contrastConfig.contrastStrength=1;nl::NaturalContrast uniform;
        for(float level:{.01f,.2f,.005f,1.f}){std::vector<nl::Color> flat(86,{level,level,level});uniform.apply(flat,contrastConfig,16);for(const auto& v:flat)require(v.r==level&&v.g==level&&v.b==level,"uniform scene never normalized despite previous scene reference");}
        nl::NaturalContrast hue;std::vector<nl::Color> mixed{{.01f,.02f,.04f},{.04f,.01f,.02f},{.2f,.4f,.8f}};const auto original=mixed;hue.apply(mixed,contrastConfig,16);
        for(size_t i=0;i<mixed.size();++i){require(near(mixed[i].r/mixed[i].g,original[i].r/original[i].g)&&near(mixed[i].b/mixed[i].g,original[i].b/original[i].g),"RGB ratios preserved before calibration");}
        // The reference adapts in elapsed time, rather than in number of captured frames.
        nl::NaturalContrast oneStep,tenSteps;auto initial=sky;oneStep.apply(initial,contrastConfig,16);initial=sky;tenSteps.apply(initial,contrastConfig,16);
        std::vector<nl::Color> changed=sky;for(auto& v:changed){v.r*=.5f;v.g*=.5f;v.b*=.5f;}
        auto whole=changed;oneStep.apply(whole,contrastConfig,100);std::vector<nl::Color> split;
        for(int i=0;i<10;++i){split=changed;tenSteps.apply(split,contrastConfig,10);}
        for(size_t i=0;i<whole.size();++i)require(near(whole[i].g,split[i].g),"reference smoothing invariant to capture cadence");
        contrastConfig.top=1;contrastConfig.left=contrastConfig.right=contrastConfig.bottom=0;contrastConfig.brightness=1;
        const auto blue=nl::encode(std::vector<nl::Color>{{0,0,.02f}},contrastConfig);require(blue[2]>0,"dark blue is not lost by a luminance black threshold");
        const auto tinted=nl::encode(std::vector<nl::Color>{{.001f,.02f,.002f}},contrastConfig);require(tinted[0]>0&&tinted[2]>0,"small hue components retained in active mode");
        const auto off=nl::encode(std::vector<nl::Color>{{.0001f,.0002f,.0001f}},contrastConfig);require(off==std::vector<uint8_t>{0,0,0},"below-black zone remains off");
        rejects([]{nl::Config invalid;invalid.contrastStrength=1.1f;invalid.validate();},"contrast strength range");
        rejects([]{nl::Config invalid;invalid.contrastStrength=std::numeric_limits<float>::quiet_NaN();invalid.validate();},"contrast NaN rejected");
        nl::NaturalContrast invalidInput;auto invalidColors=sky;invalidColors[0].r=std::numeric_limits<float>::quiet_NaN();invalidInput.apply(invalidColors,contrastConfig,16);require(invalidColors[0].r==0&&std::isfinite(invalidColors[1].g),"nonfinite colors do not poison scene adaptation");
        // Cost of the actual extra processing, without screenshot capture or USB I/O.
        std::vector<nl::Color> source(86),working(86);for(size_t i=0;i<source.size();++i){float level=.006f+.002f*float(i%24);source[i]={level*.2f,level,level*.4f};}
        nl::NaturalContrast benchmark;contrastConfig.contrastStrength=.4f;double checksum=0;
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<20000;++i){std::copy(source.begin(),source.end(),working.begin());benchmark.apply(working,contrastConfig,16);checksum+=working[0].g;}
        std::cout<<"Natural contrast CPU benchmark: "<<std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/20000<<" us/frame, 86 zones including copy, checksum "<<checksum<<"\n";
    }
    // Optimized build benchmark: output pipeline only, not capture or game impact.
    c={};colors.assign(c.count(),{.25f,.4f,.8f});std::vector<nl::Color> state=colors;
    {
        // Partial GPU copy plan: every sampled pixel must be inside a copied region.
        auto covered=[](const std::vector<nl::PixelRect>& regions,uint32_t x,uint32_t y){for(const auto& r:regions)if(x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom)return true;return false;};
        for(int rotation:{1,2,3,4})for(auto size:{std::pair<uint32_t,uint32_t>{2560,1440},{3840,2160},{1920,1080},{1080,1920}}){
            nl::Config frame;frame.top=27;frame.right=17;frame.bottom=25;frame.left=17;frame.depth=.08f;frame.verticalDepth=.05f;
            const auto frameZones=nl::makeZones(frame);const auto regions=nl::captureRegions(frameZones,size.first,size.second,rotation);
            uint64_t area=0;for(const auto& r:regions){require(r.left<r.right&&r.top<r.bottom&&r.right<=size.first&&r.bottom<=size.second,"capture region inside surface");area+=uint64_t(r.right-r.left)*(r.bottom-r.top);}
            require(area*2<uint64_t(size.first)*size.second,"border layout copies less than half of the screen");
            require(regions.size()<=6,"border layout needs only a few copies");
            for(const auto& z:frameZones)for(int sy=0;sy<16;++sy)for(int sx=0;sx<16;++sx){
                float u=z.left+(z.right-z.left)*(sx+.5f)/16,v=z.top+(z.bottom-z.top)*(sy+.5f)/16;
                if(rotation==2){float t=u;u=v;v=1-t;}else if(rotation==3){u=1-u;v=1-v;}else if(rotation==4){float t=u;u=1-v;v=t;}
                const uint32_t x=std::min(uint32_t(u*size.first),size.first-1),y=std::min(uint32_t(v*size.second),size.second-1);
                require(covered(regions,x,y),"every shader sample lies in a copied region");
            }
        }
        const std::vector<nl::Zone> whole{{0,0,1,1}};const auto all=nl::captureRegions(whole,1920,1080,1);
        require(all.size()==1&&all[0].left==0&&all[0].top==0&&all[0].right==1920&&all[0].bottom==1080,"full-screen zone falls back to one full copy");
        rejects([]{nl::captureRegions(std::vector<nl::Zone>{{0,0,1,1}},0,1080,1);},"empty surface rejected");
    }
    {
        // FPS sensor statistics.
        std::vector<double> steady;for(int i=0;i<=600;++i)steady.push_back(i/120.0);
        auto s=nl::frameStats(steady,steady.back()+.001);
        require(std::abs(s.fps-120)<.5&&std::abs(s.frameMs-1000.0/120)<.05&&std::abs(s.lowFps-120)<.5,"steady 120 fps");
        std::vector<double> hitch;double time=0;for(int i=0;i<1000;++i){time+=(i%100==50)?.050:1/144.0;hitch.push_back(time);}
        s=nl::frameStats(hitch,time);require(s.fps>120&&s.lowFps<=21&&s.lowFps>=19,"1 percent low reflects 50 ms hitches");
        require(nl::frameStats(steady,steady.back()+3).fps==0,"stopped application reports zero");
        require(nl::frameStats(std::vector<double>{1.0},1.0).frames==0,"single present gives no rate");
        std::vector<double> few{0,.1,.2};s=nl::frameStats(few,.2);require(std::abs(s.fps-10)<1e-6&&s.lowFps==0,"low needs enough samples");
        s=nl::frameStats(steady,steady.back()+1.5);require(std::abs(s.fps-120)<.5,"late batched delivery keeps the rate stable");
    }
    {
        // LED colorimetry: what the strip emits must have the screen's chromaticity.
        auto xyOf=[](const std::array<float,9>& m,nl::Color d){const float X=m[0]*d.r+m[1]*d.g+m[2]*d.b,Y=m[3]*d.r+m[4]*d.g+m[5]*d.b,Z=m[6]*d.r+m[7]*d.g+m[8]*d.b;return std::pair<float,float>{X/(X+Y+Z),Y/(X+Y+Z)};};
        const std::array<float,9> srgbXyz{0.4124564f,0.3575761f,0.1804375f,0.2126729f,0.7151522f,0.0721750f,0.0193339f,0.1191920f,0.9503041f};
        for(int profile=1;profile<nl::ledProfileCount();++profile){
            const auto led=nl::ledToXyz(profile);const auto toLed=nl::ledMatrix(profile,1);
            const auto native=xyOf(led,{1,1,1});require(native.second<.30f&&native.first<.30f,"uncorrected LED white is bluish");
            const auto white=nl::applyMatrix(toLed,{1,1,1});const auto w=xyOf(led,white);
            require(std::abs(w.first-.3127f)<.001f&&std::abs(w.second-.3290f)<.001f,"screen white becomes D65 white on the LEDs");
            require(std::max({white.r,white.g,white.b})>.999f&&white.b<.6f,"white uses full range and much less blue");
            // Mixed colors are inside the LED gamut: exact. Pure sRGB green/blue sit at its
            // edge for some profiles and are clipped, within 0.02 in xy.
            for(const auto& col:std::vector<nl::Color>{{1,0,0},{0,1,0},{0,0,1},{1,.5f,.1f},{.955f,.578f,.262f},{.2f,.6f,.9f},{.5f,.5f,.5f}}){
                const bool primary=(col.r==0)+(col.g==0)+(col.b==0)==2;const float tolerance=primary?.02f:.001f;
                const auto want=xyOf(srgbXyz,col),got=xyOf(led,nl::applyMatrix(toLed,col));
                require(std::abs(want.first-got.first)<tolerance&&std::abs(want.second-got.second)<tolerance,"LED chromaticity matches the screen color");
            }
            const auto back=nl::ledDriveToScreen(nl::applyMatrix(toLed,{.3f,.5f,.2f}),[&]{nl::Config k;k.ledProfile=profile;return k;}());
            require(near(back.r,.3f,1e-4f)&&near(back.g,.5f,1e-4f)&&near(back.b,.2f,1e-4f),"preview inverts the LED conversion");
        }
        const auto none=nl::ledMatrix(1,0);require(none==std::array<float,9>{1,0,0,0,1,0,0,0,1},"zero strength is identity");
        nl::Config plain;plain.top=1;plain.right=plain.bottom=plain.left=0;plain.brightness=1;plain.black=0;plain.gamma=2.2f;
        auto converted=plain;converted.ledProfile=1;
        const auto plainWhite=nl::encode(std::vector<nl::Color>{{1,1,1}},plain),ledWhite=nl::encode(std::vector<nl::Color>{{1,1,1}},converted);
        require(plainWhite==std::vector<uint8_t>({255,255,255})&&std::max({ledWhite[0],ledWhite[1],ledWhite[2]})==255&&ledWhite[2]<160,"encode applies the LED white balance");
        // Vibrance in OKLab: muted colors gain chroma, hue and lightness stay, neutrals stay.
        auto lch=[](nl::Color c){auto l=nl::oklabFromLinear(c);return std::array<float,3>{l.r,std::hypot(l.g,l.b),std::atan2(l.b,l.g)};};
        const nl::Color sky{.955f,.578f,.262f},neon{.8f,.02f,.9f},grey{.4f,.4f,.4f};
        const auto skyBefore=lch(sky),skyAfter=lch(nl::vibrance(sky,1));
        require(skyAfter[1]/skyAfter[0]>skyBefore[1]/skyBefore[0]*1.4f&&std::abs(skyAfter[2]-skyBefore[2])<.01f&&skyAfter[0]>skyBefore[0]*.85f,"sunset sky gains colorfulness with the same hue, slightly dimmer at most");
        const nl::Color dusk{.3f,.18f,.08f};const auto duskAfter=lch(nl::vibrance(dusk,1)),duskBefore=lch(dusk);
        require(duskAfter[1]>duskBefore[1]*1.5f&&std::abs(duskAfter[0]-duskBefore[0])<.002f,"darker muted colors gain chroma at constant lightness");
        const auto neonBefore=lch(neon),neonAfter=lch(nl::vibrance(neon,1));require(neonAfter[1]<neonBefore[1]*1.02f,"saturated neon barely changes");
        // Overcast sky: a grey with a slight blue tint must not turn blue.
        const nl::Color overcast{nl::srgbToLinear(150/255.f),nl::srgbToLinear(155/255.f),nl::srgbToLinear(165/255.f)};
        const auto overcastBefore=lch(overcast),overcastAfter=lch(nl::vibrance(overcast,1));
        require(overcastAfter[1]<overcastBefore[1]*1.01f,"slightly tinted grey keeps its chroma");
        const auto g2=nl::vibrance(grey,1);require(near(g2.r,.4f,1e-4f)&&near(g2.g,.4f,1e-4f)&&near(g2.b,.4f,1e-4f),"grey stays neutral");
        for(float vr=0;vr<=1;vr+=.1f)for(float vg=0;vg<=1;vg+=.1f)for(float vb=0;vb<=1;vb+=.1f){const auto v=nl::vibrance({vr,vg,vb},1);require(v.r>=0&&v.g>=0&&v.b>=0&&v.r<=1&&v.g<=1&&v.b<=1,"vibrance stays in gamut");}
        const auto round=nl::linearFromOklab(nl::oklabFromLinear(sky));require(near(round.r,sky.r,1e-4f)&&near(round.g,sky.g,1e-4f)&&near(round.b,sky.b,1e-4f),"OKLab round trip");
    }
    {
        // Picture preview: CPU twin of the GPU reducer.
        nl::ReferenceImage flat{4,2,std::vector<uint32_t>(8,0x80C040)};
        nl::Config frame;frame.top=3;frame.right=2;frame.bottom=3;frame.left=2;
        for(auto zone:nl::sampleZones(flat,frame))require(near(zone.r,nl::srgbToLinear(128/255.f))&&near(zone.g,nl::srgbToLinear(192/255.f))&&near(zone.b,nl::srgbToLinear(64/255.f)),"uniform picture gives its color to every zone");
        frame.averaging=1;for(auto zone:nl::sampleZones(flat,frame))require(near(zone.g,nl::srgbToLinear(192/255.f)),"visual averaging of a uniform picture");
        // Same half grey / half red case as the GPU test, same expected weighting.
        nl::ReferenceImage neon{96,64,std::vector<uint32_t>(96*64)};
        for(int y=0;y<64;++y)for(int x=0;x<96;++x)neon.pixels[size_t(y)*96+x]=x>=48?0xFF0000u:0x808080u;
        for(float dominance:{0.f,.5f,1.f}){
            nl::Config one;one.top=1;one.right=one.bottom=one.left=0;one.customZones={{0,0,1,1}};one.dominance=dominance;
            const auto zone=nl::sampleZones(neon,one)[0];const float grey=nl::srgbToLinear(128/255.f),wNeon=1+8*dominance;
            require(near(zone.r,(grey+wNeon)/(1+wNeon),1e-4f)&&near(zone.g,grey/(1+wNeon),1e-4f),"CPU twin matches the GPU dominant color reference");
        }
        nl::Config led;led.top=1;led.right=led.bottom=led.left=0;led.customZones={{0,0,1,1}};led.brightness=1;led.black=0;
        auto plainFrame=nl::imageTestFrame(flat,led);led.ledProfile=1;auto ledFrame=nl::imageTestFrame(flat,led);
        require(plainFrame.size()==3&&ledFrame!=plainFrame,"picture test frame uses the full color pipeline");
        rejects([]{nl::sampleZones(nl::ReferenceImage{2,2,{1,2,3}},nl::Config{});},"inconsistent picture rejected");
    }
    {
        // Black bars: letterbox 2.39:1 on 16:9 (12.8 % top and bottom), pillarbox 4:3.
        auto frame=[](float top,float bottom,float left,float right,float level){
            return [=](float u,float v){const bool bar=v<top||v>1-bottom||u<left||u>1-right;const float x=bar?.02f:level;return nl::Color{x,x*.8f,x*.6f};};};
        auto movie=nl::detectBars(nl::barProfile(frame(.128f,.128f,0,0,.6f)));
        require(near(movie.top,.128f,.004f)&&near(movie.bottom,.128f,.004f)&&near(movie.left,0)&&near(movie.right,0),"letterbox measured on each side");
        auto old=nl::detectBars(nl::barProfile(frame(0,0,.125f,.125f,.6f)));
        require(near(old.left,.125f,.004f)&&near(old.right,.125f,.004f)&&near(old.top,0),"pillarbox measured on each side");
        auto dark=nl::detectBars(nl::barProfile(frame(.128f,.128f,0,0,.05f)));
        require(dark.top<0&&dark.bottom<0&&dark.left<0,"dark scene gives no information");
        nl::BarTracker tracker;nl::Bars applied;
        for(int i=0;i<40;++i)applied=tracker.update(movie,1/30.f); // 1.33 s
        require(applied.top==0,"a new bar waits 1.5 s before cropping");
        for(int i=0;i<10;++i)applied=tracker.update(movie,1/30.f);
        require(near(applied.top,.128f,.004f)&&near(applied.bottom,applied.top),"stable letterbox applied symmetrically");
        auto subtitles=movie;subtitles.bottom=.02f;
        for(int i=0;i<90;++i)applied=tracker.update(subtitles,1/30.f);
        require(near(applied.top,.128f,.004f),"subtitles in the bottom bar keep the crop");
        for(int i=0;i<90;++i)applied=tracker.update(dark,1/30.f);
        require(near(applied.top,.128f,.004f),"dark scene keeps the crop");
        const nl::Bars full{0,0,0,0};
        for(int i=0;i<10;++i)applied=tracker.update(full,1/30.f);
        require(applied.top==0&&applied.bottom==0,"returning to full screen restores within 0.33 s");
        // Zones follow the picture; regions cover every probe pixel, any rotation.
        const auto content=nl::contentArea({.128f,.128f,.1f,.1f});
        const auto mapped=nl::mapToContent(std::vector<nl::Zone>{{0,0,1,.08f}},content);
        require(near(mapped[0].top,.128f)&&near(mapped[0].bottom,.128f+.08f*(1-.256f))&&near(mapped[0].left,.1f)&&near(mapped[0].right,.9f),"zones mapped into the picture");
        for(int rotation:{1,2,3,4}){
            const uint32_t w=rotation%2?1920u:1080u,h=rotation%2?1080u:1920u;const auto regions=nl::barDetectionRegions(w,h,rotation);
            for(int line=0;line<4*nl::barLines;line+=7)for(int j=0;j<nl::barSamples;++j){
                auto [u,v]=nl::barProbe(line,j);if(rotation==2){float t=u;u=v;v=1-t;}else if(rotation==3){u=1-u;v=1-v;}else if(rotation==4){float t=u;u=1-v;v=t;}
                const uint32_t x=std::min(uint32_t(u*w),w-1),y=std::min(uint32_t(v*h),h-1);bool covered=false;
                for(const auto& r:regions)covered=covered||(x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom);
                require(covered,"every bar probe pixel is copied");
            }
        }
        // Picture preview: a letterboxed screenshot gives the colors of the picture only.
        nl::ReferenceImage film{320,180,std::vector<uint32_t>(320*180,0)};
        for(int y=23;y<157;++y)for(int x=0;x<320;++x)film.pixels[size_t(y)*320+x]=0xC08040;
        nl::Config cinema;cinema.top=10;cinema.right=6;cinema.bottom=10;cinema.left=6;cinema.blackBars=true;
        for(const auto& zone:nl::sampleZones(film,cinema))require(near(zone.r,nl::srgbToLinear(192/255.f),1e-4f),"letterboxed picture: every LED reads the film");
        cinema.blackBars=false;require(nl::sampleZones(film,cinema)[0].r<.01f,"without detection the top LEDs read the bar");
    }
    constexpr int iterations=20000;size_t consumed=0;
    const auto begin=std::chrono::steady_clock::now();
    for(int i=0;i<iterations;++i){nl::smooth(state,colors,.3f);auto bytes=nl::encode(state,c);auto packets=nl::ddpPackets(bytes,1);consumed+=packets[0][10];}
    const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count()/iterations;
    std::cout<<"PASS "<<checks<<" checks\nCPU benchmark: "<<us<<" us/frame, "<<c.count()<<" LEDs, smoothing + encode + DDP, checksum "<<consumed<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
