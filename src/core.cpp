#include "core.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <locale>

namespace nl {
std::vector<LedPoint> physicalPositions(const Config& config){
    config.validate();if(!config.ledPositions.empty())return config.ledPositions;
    std::vector<LedPoint> result(config.count());int counts[]{config.top,config.right,config.bottom,config.left};
    for(size_t led=0;led<result.size();++led){auto index=zoneIndex(led,config);int edge=0;while(edge<3&&index>=size_t(counts[edge])){index-=counts[edge];++edge;}
        float along=(float(index)+.5f)/counts[edge];
        result[led]=edge==0?LedPoint{along,0}:edge==1?LedPoint{1,along}:edge==2?LedPoint{1-along,1}:LedPoint{0,1-along};
    }return result;
}
void placePhysicalLed(Config& config,int led,LedPoint point){
    if(led<0||led>=config.count()||!std::isfinite(point.x)||!std::isfinite(point.y)||point.x<0||point.x>1||point.y<0||point.y>1)throw std::runtime_error("Position de LED invalide.");
    auto next=config;next.ledPositions=physicalPositions(config);next.ledPositions[led]=point;
    auto zones=makeZones(config);auto& z=zones[zoneIndex(size_t(led),config)];float w=z.right-z.left,h=z.bottom-z.top;
    z.left=std::clamp(point.x-w/2,0.f,1-w);z.top=std::clamp(point.y-h/2,0.f,1-h);z.right=z.left+w;z.bottom=z.top+h;
    next.customZones=std::move(zones);next.validate();config=std::move(next);
}
std::array<std::vector<size_t>,4> screenWalk(const Config& config){
    const auto points=physicalPositions(config);std::array<std::vector<size_t>,4> groups;
    for(size_t i=0;i<points.size();++i){auto p=points[i];float distances[]{p.y,1-p.x,1-p.y,p.x};auto edge=std::min_element(distances,distances+4)-distances;groups[edge].push_back(i);}
    for(int edge=0;edge<4;++edge)std::stable_sort(groups[edge].begin(),groups[edge].end(),[&](size_t a,size_t b){float va=edge%2==0?points[a].x:points[a].y,vb=edge%2==0?points[b].x:points[b].y;return edge<2?va<vb:va>vb;});return groups;
}
std::vector<LedPoint> readPositions(const std::wstring& file){
    std::ifstream input{std::filesystem::path(file)};input.imbue(std::locale::classic());if(!input)throw std::runtime_error("Lecture du placement LED impossible.");
    std::vector<LedPoint> values;std::string line;while(std::getline(input,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);row.imbue(std::locale::classic());LedPoint p;std::string extra;
        if(!(row>>p.x>>p.y)||(row>>extra)||!std::isfinite(p.x)||!std::isfinite(p.y)||p.x<0||p.x>1||p.y<0||p.y>1)throw std::runtime_error("Placement LED invalide : deux nombres entre 0 et 1 par ligne.");
        values.push_back(p);if(values.size()>4096)throw std::runtime_error("Trop de positions LED.");}
    if(values.empty())throw std::runtime_error("Placement LED vide.");return values;
}
void writePositions(const std::wstring& file,std::span<const LedPoint> positions){
    Config validation;validation.top=int(positions.size());validation.right=validation.bottom=validation.left=0;validation.ledPositions.assign(positions.begin(),positions.end());validation.validate();
    std::ofstream output{std::filesystem::path(file)};output.imbue(std::locale::classic());if(!output)throw std::runtime_error("Enregistrement du placement LED impossible.");
    output<<"# Nullight positions v1: physical cable order, x y (0..1)\n"<<std::setprecision(9);for(auto p:positions)output<<p.x<<' '<<p.y<<'\n';if(!output)throw std::runtime_error("Ecriture du placement LED incomplete.");
}
ColorComparison compareColors(std::span<const Color> source,std::span<const Color> processed,const Config& config){
    auto c=config;c.order="RGB";c.offset=0;c.reverse=false;ColorComparison result;result.corrected=encode(processed,c);
    c.brightness=1;c.gamma=1;c.channelGamma={1,1,1};c.gain={1,1,1};c.saturation=1;c.black=0;c.contrastStrength=0;c.whiteCompensation=0;c.ledProfile=0;c.vibrance=0;result.source=encode(source,c);return result;
}
Color referenceColor(float x,float y,int style){
    x=std::clamp(x,0.f,1.f);y=std::clamp(y,0.f,1.f);
    if(style==0)return y<.5f?(x<.5f?Color{1,0,0}:Color{0,1,0}):(x<.5f?Color{0,0,1}:Color{1,1,0});
    if(style==2){float v=.02f+.78f*x;return {v,v,v};}
    float hue=x*5.999f;int sector=int(hue);float f=hue-sector;
    Color c;switch(sector){case 0:c={1,f,0};break;case 1:c={1-f,1,0};break;case 2:c={0,1,f};break;case 3:c={0,1-f,1};break;case 4:c={f,0,1};break;default:c={1,0,1-f};}
    float light=.25f+.75f*(1-y);return {c.r*light,c.g*light,c.b*light};
}
void setPhysicalZone(Config& config,int physicalLed,Zone zone){
    if(physicalLed<0||physicalLed>=config.count())throw std::runtime_error("Numero de LED invalide.");
    auto next=config;next.customZones=makeZones(config);next.customZones[zoneIndex(size_t(physicalLed),config)]=zone;next.validate();config=std::move(next);
}
std::vector<uint8_t> layoutTestFrame(const Config& config,int selected,bool identify,int style){
    config.validate();if(selected<0||selected>=config.count()||style<0||style>2)throw std::runtime_error("Test de disposition invalide.");
    auto output=config;output.brightness=std::min(config.brightness,.35f);output.contrastStrength=0;output.whiteCompensation=0;output.ledProfile=0;output.vibrance=0;
    std::vector<Color> colors(config.count());
    if(identify)colors[zoneIndex(size_t(selected),config)]={1,1,1};
    else{
        const auto zones=makeZones(config);
        for(size_t i=0;i<zones.size();++i){const auto z=zones[i];Color sum{};
            for(int y=0;y<9;++y)for(int x=0;x<9;++x){auto v=referenceColor(z.left+(z.right-z.left)*(x+.5f)/9,z.top+(z.bottom-z.top)*(y+.5f)/9,style);
                if(config.averaging==0)v={srgbToLinear(v.r),srgbToLinear(v.g),srgbToLinear(v.b)};
                sum.r+=v.r;sum.g+=v.g;sum.b+=v.b;}
            sum={sum.r/81,sum.g/81,sum.b/81};
            if(config.averaging==1)sum={srgbToLinear(sum.r),srgbToLinear(sum.g),srgbToLinear(sum.b)};
            colors[i]=sum;
        }
    }
    return encode(colors,output);
}
std::vector<Color> sampleZones(const Config& config,const std::function<Color(float,float)>& srgbAt){
    return sampleZones(config,srgbAt,Zone{0,0,1,1});
}
std::vector<Color> sampleZones(const Config& config,const std::function<Color(float,float)>& srgbAt,const Zone& content){
    const auto zones=mapToContent(makeZones(config),content);
    const int side=config.samples==64?8:config.samples==256?16:32,samples=side*side;
    std::vector<Color> result(zones.size());
    for(size_t z=0;z<zones.size();++z){
        const auto& zone=zones[z];double r=0,g=0,b=0,weights=0;
        for(int i=0;i<samples;++i){
            const float u=zone.left+(zone.right-zone.left)*((i%side)+.5f)/side,v=zone.top+(zone.bottom-zone.top)*((i/side)+.5f)/side;
            Color value=srgbAt(u,v);
            if(config.averaging==0)value={srgbToLinear(value.r),srgbToLinear(value.g),srgbToLinear(value.b)};
            const double weight=1+8.0*config.dominance*(std::max({value.r,value.g,value.b})-std::min({value.r,value.g,value.b}));
            r+=value.r*weight;g+=value.g*weight;b+=value.b*weight;weights+=weight;
        }
        Color mean{float(r/weights),float(g/weights),float(b/weights)};
        if(config.averaging==1)mean={srgbToLinear(mean.r),srgbToLinear(mean.g),srgbToLinear(mean.b)};
        result[z]=mean;
    }
    return result;
}
namespace {
std::function<Color(float,float)> pictureSampler(const ReferenceImage& image){
    if(image.width<1||image.height<1||image.pixels.size()!=size_t(image.width)*size_t(image.height))throw std::runtime_error("Image de reference invalide.");
    return [&image](float u,float v){
        const int x=std::min(int(u*image.width),image.width-1),y=std::min(int(v*image.height),image.height-1);
        const uint32_t p=image.pixels[size_t(y)*image.width+x];
        return Color{((p>>16)&255)/255.f,((p>>8)&255)/255.f,(p&255)/255.f};
    };
}
}
Zone pictureContent(const ReferenceImage& image,const Config& config){
    if(!config.blackBars)return {0,0,1,1};
    // A single picture has no history: apply the symmetric result right away.
    BarTracker tracker;
    return contentArea(tracker.update(detectBars(barProfile(pictureSampler(image))),10));
}
std::pair<float,float> barProbe(int line,int sample){
    const int side=line/barLines,k=line%barLines;const float t=barLinePosition(k),s=barSamplePosition(sample);
    return side==0?std::pair{s,t}:side==1?std::pair{s,1-t}:side==2?std::pair{t,s}:std::pair{1-t,s};
}
std::vector<float> barProfile(const std::function<Color(float,float)>& srgbAt){
    std::vector<float> profile(4*barLines,0.f);
    for(int line=0;line<4*barLines;++line)for(int j=0;j<barSamples;++j){
        const auto [u,v]=barProbe(line,j);const auto c=srgbAt(u,v);
        profile[size_t(line)]=std::max({profile[size_t(line)],c.r,c.g,c.b});
    }
    return profile;
}
Bars detectBars(std::span<const float> profile){
    if(profile.size()!=size_t(4*barLines))throw std::runtime_error("Profil de bandes noires invalide.");
    float sides[4];
    for(int side=0;side<4;++side){
        sides[side]=-1;
        for(int k=0;k<barLines;++k)if(profile[size_t(side*barLines+k)]>barThreshold){sides[side]=float(k)/barLines*barReach;break;}
    }
    return {sides[0],sides[1],sides[2],sides[3]};
}
Bars BarTracker::update(const Bars& d,float seconds){
    const float pairs[2][2]{{d.top,d.bottom},{d.left,d.right}};
    for(int axis=0;axis<2;++axis){
        const float a=pairs[axis][0],b=pairs[axis][1];
        // Unknown side (dark scene) or asymmetric (subtitles, logo, dark sky): keep.
        if(a<0||b<0||std::abs(a-b)>.015f){pending_[axis]=-1;continue;}
        float target=std::min(a,b);if(target<.01f)target=0; // Ignore thin borders.
        if(std::abs(target-current_[axis])<=.004f){pending_[axis]=-1;continue;}
        if(pending_[axis]>=0&&std::abs(target-pending_[axis])<=.004f)timer_[axis]+=seconds;
        else{pending_[axis]=target;timer_[axis]=seconds;}
        // Showing more picture is safe and fast; cropping more waits for a stable image.
        if(timer_[axis]>=(target<current_[axis]?.3f:1.5f)){current_[axis]=target;pending_[axis]=-1;}
    }
    return current();
}
Zone contentArea(const Bars& b){return {b.left,b.top,1-b.right,1-b.bottom};}
std::vector<Zone> mapToContent(std::span<const Zone> zones,const Zone& c){
    std::vector<Zone> mapped(zones.begin(),zones.end());const float w=c.right-c.left,h=c.bottom-c.top;
    if(c.left==0&&c.top==0&&c.right==1&&c.bottom==1)return mapped;
    for(auto& z:mapped)z={c.left+z.left*w,c.top+z.top*h,c.left+z.right*w,c.top+z.bottom*h};
    return mapped;
}
std::vector<PixelRect> barDetectionRegions(uint32_t width,uint32_t height,int rotation){
    if(width==0||height==0)throw std::runtime_error("Surface de capture invalide.");
    auto map=[rotation](float u,float v){
        if(rotation==2)return std::pair{v,1-u};if(rotation==3)return std::pair{1-u,1-v};if(rotation==4)return std::pair{1-v,u};return std::pair{u,v};
    };
    std::vector<PixelRect> regions;
    auto line=[&](float u0,float v0,float u1,float v1){
        // One display line: its fixed surface coordinate gives 3 pixels (float margin),
        // the other axis spans the whole surface.
        const auto a=map(u0,v0),b=map(u1,v1);
        if(std::abs(a.first-b.first)<1e-6f){const auto x=uint32_t(std::min(double(width-1),std::floor(double(a.first)*width)));regions.push_back({x>0?x-1:0,0,std::min(width,x+2),height});}
        else{const auto y=uint32_t(std::min(double(height-1),std::floor(double(a.second)*height)));regions.push_back({0,y>0?y-1:0,width,std::min(height,y+2)});}
    };
    for(int j=0;j<barSamples;++j){const float s=barSamplePosition(j);line(s,0,s,1);line(0,s,1,s);}
    return regions;
}
std::vector<Color> sampleZones(const ReferenceImage& image,const Config& config){
    const auto sampler=pictureSampler(image);
    return sampleZones(config,sampler,pictureContent(image,config));
}
std::vector<uint8_t> imageTestFrame(const ReferenceImage& image,const Config& config){
    config.validate();return encode(sampleZones(image,config),config);
}
void Config::validate() const {
    auto finiteRange=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
    if(top<0||right<0||bottom<0||left<0||top>4096||right>4096||bottom>4096||left>4096||count()<1||count()>4096)
        throw std::runtime_error("Le total doit etre compris entre 1 et 4096 LED.");
    if(monitor<0||fps<1||fps>144||captureFps<1||captureFps>144||offset<0||offset>=count()||protocol<0||protocol>2||baud<9600||baud>4000000)
        throw std::runtime_error("Ecran, cadence, decalage, protocole ou debit invalide.");
    if(samples!=64&&samples!=256&&samples!=1024) throw std::runtime_error("Echantillons : 64, 256 ou 1024.");
    if(averaging<0||averaging>1)throw std::runtime_error("Methode de calcul des couleurs invalide.");
    if(!finiteRange(depth,.005f,.5f)||!finiteRange(verticalDepth,.005f,.5f)||!finiteRange(cropX,0,.4f)||!finiteRange(cropY,0,.4f)||
       !finiteRange(smoothMs,0,1000)||!finiteRange(brightness,0,1)||!finiteRange(gamma,.1f,4)||
       !finiteRange(gain.r,0,3)||!finiteRange(gain.g,0,3)||!finiteRange(gain.b,0,3)||
       !finiteRange(black,0,.1f)||!finiteRange(hdrWhite,80,1000))
        throw std::runtime_error("Reglage couleur ou geometrie hors limites.");
    if(!finiteRange(whiteCompensation,0,1))throw std::runtime_error("Compensation du blanc : 0 a 100 % attendus.");
    if(ledProfile<0||ledProfile>=ledProfileCount()||!finiteRange(ledCorrection,0,1)||!finiteRange(vibrance,0,1)||!finiteRange(dominance,0,1))
        throw std::runtime_error("Type de LED, correction des LED, vibrance ou couleur dominante hors limites.");
    if(!finiteRange(contrastStrength,0,1)||!finiteRange(saturation,0,3)||!finiteRange(channelGamma.r,.1f,4)||!finiteRange(channelGamma.g,.1f,4)||!finiteRange(channelGamma.b,.1f,4))throw std::runtime_error("Contraste, saturation ou gamma RGB hors limites.");
    if(!customZones.empty()&&customZones.size()!=size_t(count()))throw std::runtime_error("Le nombre de zones personnalisees doit correspondre au nombre de LED.");
    if(!ledPositions.empty()&&ledPositions.size()!=size_t(count()))throw std::runtime_error("Le placement doit contenir une position par LED physique.");
    for(auto p:ledPositions)if(!finiteRange(p.x,0,1)||!finiteRange(p.y,0,1))throw std::runtime_error("Position LED hors de l'ecran.");
    for(const auto& z:customZones)if(!finiteRange(z.left,0,1)||!finiteRange(z.right,0,1)||!finiteRange(z.top,0,1)||!finiteRange(z.bottom,0,1)||z.left>=z.right||z.top>=z.bottom)throw std::runtime_error("Zone personnalisee invalide : coordonnees entre 0 et 1, surface positive.");
    auto sorted=order; std::sort(sorted.begin(),sorted.end());
    if(sorted!="BGR") throw std::runtime_error("Ordre couleur attendu : RGB, RBG, GRB, GBR, BRG ou BGR.");
    if(protocol==1&&host.empty()) throw std::runtime_error("Adresse IPv4 du controleur manquante.");
    if(protocol==2&&(serial.size()<4||serial.substr(0,3)!=L"COM"||serial.find_first_not_of(L"0123456789",3)!=std::wstring::npos))
        throw std::runtime_error("Port USB attendu : COM3, COM10, etc.");
}
std::vector<Zone> makeZones(const Config& c) {
    c.validate(); if(!c.customZones.empty())return c.customZones;
    std::vector<Zone> z; z.reserve(c.count());
    const float x=c.cropX,y=c.cropY,w=1-2*x,h=1-2*y,d=c.depth;
    for(int i=0;i<c.top;++i) z.push_back({x+w*i/c.top,y,x+w*(i+1)/c.top,y+h*d});
    for(int i=0;i<c.right;++i) z.push_back({x+w*(1-c.verticalDepth),y+h*i/c.right,x+w,y+h*(i+1)/c.right});
    for(int i=0;i<c.bottom;++i) z.push_back({x+w*(1-float(i+1)/c.bottom),y+h*(1-d),x+w*(1-float(i)/c.bottom),y+h});
    for(int i=0;i<c.left;++i) z.push_back({x,y+h*(1-float(i+1)/c.left),x+w*c.verticalDepth,y+h*(1-float(i)/c.left)});
    return z;
}
size_t zoneIndex(size_t i,const Config& c) {
    const auto n=size_t(c.count());
    return c.reverse?(size_t(c.offset)+n-i%n)%n:(i+size_t(c.offset))%n;
}
size_t physicalIndex(size_t zone,const Config& c){const auto n=size_t(c.count());return c.reverse?(size_t(c.offset)+n-zone%n)%n:(zone+n-size_t(c.offset))%n;}
int startOffset(const Config& c,int edge,float position) {
    c.validate();
    if(edge<0||edge>3||!std::isfinite(position)||position<0||position>1)throw std::runtime_error("Position de depart invalide.");
    const int counts[]{c.top,c.right,c.bottom,c.left};
    if(counts[edge]==0)throw std::runtime_error("Le cote choisi ne contient aucune LED.");
    int local=std::min(counts[edge]-1,int(position*counts[edge]));
    if(edge>=2)local=counts[edge]-1-local;
    int offset=local;for(int i=0;i<edge;++i)offset+=counts[i];return offset;
}
std::vector<Zone> physicalZones(const Config& c) {
    const auto zones=makeZones(c);std::vector<Zone> mapped(zones.size());
    for(size_t i=0;i<zones.size();++i)mapped[i]=zones[zoneIndex(i,c)];return mapped;
}
void resizeCaptureDepth(Config& c,float horizontal,float vertical) {
    c.validate();auto next=c;next.depth=horizontal;next.verticalDepth=vertical;next.validate();
    // Preserve imported layout, tangential boundaries, starting LED and wiring order.
    for(size_t i=0;i<next.customZones.size();++i){
        auto& zone=next.customZones[i];
        if(i<size_t(c.top))zone.bottom=std::min(1.f,zone.top+horizontal);
        else if(i<size_t(c.top+c.right))zone.left=std::max(0.f,zone.right-vertical);
        else if(i<size_t(c.top+c.right+c.bottom))zone.top=std::max(0.f,zone.bottom-horizontal);
        else zone.right=std::min(1.f,zone.left+vertical);
    }
    next.validate();c=std::move(next);
}
std::vector<Zone> readZones(const std::wstring& file) {
    std::ifstream input{std::filesystem::path(file)};input.imbue(std::locale::classic());
    if(!input)throw std::runtime_error("Impossible de lire le fichier de zones.");
    std::vector<Zone> zones;std::string line;
    while(std::getline(input,line)) {
        if(line.empty()||line[0]=='#')continue;
        std::istringstream row(line);row.imbue(std::locale::classic());nl::Zone z;std::string extra;
        if(!(row>>z.left>>z.top>>z.right>>z.bottom)||(row>>extra))throw std::runtime_error("Fichier de zones invalide : quatre nombres attendus par ligne.");
        zones.push_back(z);if(zones.size()>4096)throw std::runtime_error("Trop de zones.");
    }
    if(zones.empty())throw std::runtime_error("Fichier de zones vide.");
    Config c;c.top=int(zones.size());c.right=c.bottom=c.left=0;c.customZones=zones;c.validate();return zones;
}
void writeZones(const std::wstring& file,std::span<const Zone> zones) {
    Config c;c.top=int(zones.size());c.right=c.bottom=c.left=0;c.customZones.assign(zones.begin(),zones.end());c.validate();
    std::ofstream output{std::filesystem::path(file)};output.imbue(std::locale::classic());
    if(!output)throw std::runtime_error("Impossible d'enregistrer les zones.");
    output<<"# Nullight zones v1: left top right bottom (0..1)\n"<<std::setprecision(9);
    for(const auto& z:zones)output<<z.left<<' '<<z.top<<' '<<z.right<<' '<<z.bottom<<'\n';
    if(!output)throw std::runtime_error("Ecriture des zones incomplete.");
}
namespace {
using Matrix=std::array<double,9>;
Matrix multiply(const Matrix& a,const Matrix& b){Matrix r{};for(int i=0;i<3;++i)for(int j=0;j<3;++j)for(int k=0;k<3;++k)r[i*3+j]+=a[i*3+k]*b[k*3+j];return r;}
Matrix inverse(const Matrix& m){
    const double det=m[0]*(m[4]*m[8]-m[5]*m[7])-m[1]*(m[3]*m[8]-m[5]*m[6])+m[2]*(m[3]*m[7]-m[4]*m[6]);
    if(std::abs(det)<1e-12)throw std::runtime_error("Profil LED invalide.");
    return {(m[4]*m[8]-m[5]*m[7])/det,(m[2]*m[7]-m[1]*m[8])/det,(m[1]*m[5]-m[2]*m[4])/det,
            (m[5]*m[6]-m[3]*m[8])/det,(m[0]*m[8]-m[2]*m[6])/det,(m[2]*m[3]-m[0]*m[5])/det,
            (m[3]*m[7]-m[4]*m[6])/det,(m[1]*m[6]-m[0]*m[7])/det,(m[0]*m[4]-m[1]*m[3])/det};
}
// sRGB primaries, D65 white (IEC 61966-2-1).
constexpr Matrix srgbToXyz{0.4124564,0.3575761,0.1804375,0.2126729,0.7151522,0.0721750,0.0193339,0.1191920,0.9503041};
struct LedPrimaries{double x[3],y[3],luminance[3];};
// Chromaticity (x, y) of the red, green and blue dies and their luminance at full drive.
// 1 Typical WS2812B/SK6812: mean of the two sources below.
// 2 Very bluish white: colorimeter measurement of a WS2812B panel (ArgyllCMS list,
//   Spyder 3): R 0.687/0.294, G 0.152/0.690, B 0.142/0.046, Y 4548/11274/2585.
// 3 Slightly bluish white: WS2812B datasheet, 620-630/515-530/465-475 nm dies,
//   550-700/1100-1400/200-400 mcd (mid values).
constexpr LedPrimaries ledPrimaries[]{
    {{1,0,0},{0,1,0},{0,0,1}}, // Unused: profile 0 means "no conversion".
    {{0.6935,0.161,0.1385},{0.2965,0.695,0.058},{1,2.24,0.524}},
    {{0.687,0.152,0.142},{0.294,0.690,0.046},{1,2.479,0.568}},
    {{0.700,0.170,0.135},{0.299,0.700,0.070},{1,2.0,0.48}},
};
Matrix ledXyz(int profile){
    if(profile<1||profile>=ledProfileCount())throw std::runtime_error("Profil LED invalide.");
    const auto& p=ledPrimaries[profile];Matrix m{};
    for(int c=0;c<3;++c){const double Y=p.luminance[c];m[c]=p.x[c]/p.y[c]*Y;m[3+c]=Y;m[6+c]=(1-p.x[c]-p.y[c])/p.y[c]*Y;}
    return m;
}
}
std::array<float,9> ledToXyz(int profile){const auto m=ledXyz(profile);std::array<float,9> r{};for(int i=0;i<9;++i)r[i]=float(m[i]);return r;}
std::array<float,9> ledMatrix(int profile,float strength){
    std::array<float,9> identity{1,0,0,0,1,0,0,0,1};
    if(profile==0||strength<=0)return identity;
    auto t=multiply(inverse(ledXyz(profile)),srgbToXyz);
    double peak=0;for(int i=0;i<3;++i)peak=std::max(peak,t[i*3]+t[i*3+1]+t[i*3+2]);
    std::array<float,9> r{};const double s=std::clamp(double(strength),0.0,1.0);
    for(int i=0;i<9;++i)r[i]=float((1-s)*identity[i]+s*t[i]/peak);
    return r;
}
Color applyMatrix(const std::array<float,9>& m,Color c){
    // Colors slightly outside the LED gamut (a negative drive) are clipped to zero.
    return {std::max(0.f,m[0]*c.r+m[1]*c.g+m[2]*c.b),std::max(0.f,m[3]*c.r+m[4]*c.g+m[5]*c.b),std::max(0.f,m[6]*c.r+m[7]*c.g+m[8]*c.b)};
}
Color ledDriveToScreen(Color drive,const Config& config){
    if(config.ledProfile==0||config.ledCorrection<=0)return drive;
    const auto f=ledMatrix(config.ledProfile,config.ledCorrection);
    Matrix m{};for(int i=0;i<9;++i)m[i]=f[i];const auto inv=inverse(m);
    std::array<float,9> r{};for(int i=0;i<9;++i)r[i]=float(inv[i]);
    return applyMatrix(r,drive);
}
Color oklabFromLinear(Color c){
    const float l=std::cbrt(0.4122214708f*c.r+0.5363325363f*c.g+0.0514459929f*c.b);
    const float m=std::cbrt(0.2119034982f*c.r+0.6806995451f*c.g+0.1073969566f*c.b);
    const float s=std::cbrt(0.0883024619f*c.r+0.2817188376f*c.g+0.6299787005f*c.b);
    return {0.2104542553f*l+0.7936177850f*m-0.0040720468f*s,1.9779984951f*l-2.4285922050f*m+0.4505937099f*s,0.0259040371f*l+0.7827717662f*m-0.8086757660f*s};
}
Color linearFromOklab(Color lab){
    const float l=lab.r+0.3963377774f*lab.g+0.2158037573f*lab.b,m=lab.r-0.1055613458f*lab.g-0.0638541728f*lab.b,s=lab.r-0.0894841775f*lab.g-1.2914855480f*lab.b;
    const float l3=l*l*l,m3=m*m*m,s3=s*s*s;
    return {4.0767416621f*l3-3.3077115913f*m3+0.2309699292f*s3,-1.2684380046f*l3+2.6097574011f*m3-0.3413193965f*s3,-0.0041960863f*l3-0.7034186147f*m3+1.7076147010f*s3};
}
Color vibrance(Color c,float amount){
    if(amount<=0||!std::isfinite(c.r)||!std::isfinite(c.g)||!std::isfinite(c.b))return c;
    const auto lab=oklabFromLinear({std::max(0.f,c.r),std::max(0.f,c.g),std::max(0.f,c.b)});
    const float chroma=std::hypot(lab.g,lab.b);
    // Greys, including slightly tinted ones (overcast sky, fog, chroma below 0.02),
    // are left alone so their tint is not amplified; the boost fades in up to chroma
    // 0.06 (pastels) and fades out toward strong colors (>= 0.25, untouched).
    const float ramp=std::clamp((chroma-.02f)/.04f,0.f,1.f),neutral=ramp*ramp*(3-2*ramp),muted=std::max(0.f,1-chroma/.25f);
    const float gain=1+2*std::clamp(amount,0.f,1.f)*neutral*muted;
    if(gain<=1.0001f)return c;
    auto positive=[](Color v){return v.r>=-1e-5f&&v.g>=-1e-5f&&v.b>=-1e-5f;};
    auto at=[&](float k){return linearFromOklab({lab.r,lab.g*k,lab.b*k});};
    auto result=at(gain);
    if(!positive(result)){ // Largest chroma that needs no negative light, same hue.
        float low=1,high=gain;
        for(int i=0;i<12;++i){const float mid=(low+high)/2;if(positive(at(mid)))low=mid;else high=mid;}
        result=at(low);
    }
    // Bright pastels (a sunset sky) cannot gain chroma at full brightness. Scale the
    // whole color down instead of clipping a channel: hue and chromaticity are kept,
    // the color is slightly dimmer, which an LED behind the screen renders well.
    const float peak=std::max({result.r,result.g,result.b});
    if(peak>1)result={result.r/peak,result.g/peak,result.b/peak};
    return {std::clamp(result.r,0.f,1.f),std::clamp(result.g,0.f,1.f),std::clamp(result.b,0.f,1.f)};
}
float srgbToLinear(float v) { return v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f); }
float linearToSrgb(float v) { v=std::clamp(v,0.f,1.f); if(v==1.f)return 1.f; return v<=.0031308f?12.92f*v:1.055f*std::pow(v,1/2.4f)-.055f; }
Color estimateLedSrgb(Color pwm){return {linearToSrgb(pwm.r),linearToSrgb(pwm.g),linearToSrgb(pwm.b)};}
Color estimateLedSrgb(Color pwm,const Config& config){return estimateLedSrgb(ledDriveToScreen(pwm,config));}
float smoothingAlpha(float dtMs,float tauMs) {return tauMs<=0?1.f:-std::expm1(-std::max(0.f,dtMs)/tauMs);}
void smooth(std::span<Color> state,std::span<const Color> target,float a) {
    if(state.size()!=target.size()) throw std::runtime_error("Taille de lissage incoherente.");
    a=std::clamp(a,0.f,1.f);
    for(size_t i=0;i<state.size();++i) {
        state[i].r+=(target[i].r-state[i].r)*a;
        state[i].g+=(target[i].g-state[i].g)*a;
        state[i].b+=(target[i].b-state[i].b)*a;
    }
}
static float luminance(const Color& v){return .2126f*v.r+.7152f*v.g+.0722f*v.b;}
void NaturalContrast::apply(std::span<Color> colors,const Config& config,float dtMs) {
    if(config.contrastStrength==0||colors.empty())return; // Exact bypass, including no statistics.
    if(!std::isfinite(config.contrastStrength)||config.contrastStrength<0||config.contrastStrength>1)throw std::runtime_error("Force du contraste invalide.");
    double sum=0;size_t count=0;float low=0,high=0;
    constexpr float floor=1e-6f;
    for(auto& value:colors){
        if(!std::isfinite(value.r)||!std::isfinite(value.g)||!std::isfinite(value.b)){value={};continue;}
        const float y=luminance(value);
        if(y<=floor||!std::isfinite(y)||std::max({value.r,value.g,value.b})<config.black)continue;
        const float logY=std::log(y);sum+=logY;
        if(count==0)low=high=logY;else{low=std::min(low,logY);high=std::max(high,logY);}++count;
    }
    if(count==0)return; // Black stays black; do not adapt toward sensor/quantization noise.
    const float targetReference=float(sum/count);
    if(!initialized_){logReference_=targetReference;initialized_=true;}
    else logReference_+=smoothingAlpha(dtMs,250.f)*(targetReference-logReference_);
    if(high-low<.02f)return; // A uniform scene is never globally brightened or darkened.
    for(auto& value:colors){
        const float y=luminance(value);
        if(y<=floor||!std::isfinite(y)||std::max({value.r,value.g,value.b})<config.black)continue;
        const float relative=(std::log(y)-logReference_)*1.44269504f;
        float gain=1.f+.30f*config.contrastStrength*std::tanh(relative);
        const float peak=std::max({value.r,value.g,value.b});
        // Clip the gain, not individual channels: preserve hue at the gamut boundary.
        if(gain>1.f&&peak>0)gain=std::max(1.f,std::min(gain,1.f/peak));
        value.r*=gain;value.g*=gain;value.b*=gain;
    }
}
std::vector<uint8_t> encode(std::span<const Color> linear,const Config& c) {
    if(linear.size()!=size_t(c.count())) throw std::runtime_error("Nombre de couleurs incoherent.");
    std::vector<uint8_t> bytes(linear.size()*3);
    const bool convert=c.ledProfile>0&&c.ledCorrection>0;
    const auto toLed=convert?ledMatrix(c.ledProfile,c.ledCorrection):std::array<float,9>{};
    for(size_t i=0;i<linear.size();++i) {
        const size_t index=zoneIndex(i,c);
        auto v=linear[index];
        if(c.contrastStrength>0&&std::max({v.r,v.g,v.b})<c.black)v={};
        const float luminance=.2126f*v.r+.7152f*v.g+.0722f*v.b;
        v={std::max(0.f,luminance+(v.r-luminance)*c.saturation),std::max(0.f,luminance+(v.g-luminance)*c.saturation),std::max(0.f,luminance+(v.b-luminance)*c.saturation)};
        // Perceptual boost first (screen color space), then the physical conversion
        // to what the LED dies must emit to show that color.
        if(c.vibrance>0)v=vibrance(v,c.vibrance);
        if(convert)v=applyMatrix(toLed,v);
        auto channel=[&](float a,float gain,float exponent){
            if(!std::isfinite(a)||a<(c.contrastStrength>0?0.f:c.black)) return 0.f;
            const auto s=linearToSrgb(a*gain);
            return std::pow(std::clamp(s,0.f,1.f),c.gamma*exponent);
        };
        Color pwm{channel(v.r,c.gain.r,c.channelGamma.r),channel(v.g,c.gain.g,c.channelGamma.g),channel(v.b,c.gain.b,c.channelGamma.b)};
        if(c.whiteCompensation>0){
            // Trilinear RGB-cube mixture: keep primary vertices, attenuate secondary
            // and white vertices independently. Work on post-gamma drive values.
            const float secondary=1/(1+c.whiteCompensation),white=1/(1+2*c.whiteCompensation);
            auto mix=[&](float own,float a,float b){return own*((1-a)*(1-b)+secondary*(a*(1-b)+(1-a)*b)+white*a*b);};
            pwm={mix(pwm.r,pwm.g,pwm.b),mix(pwm.g,pwm.r,pwm.b),mix(pwm.b,pwm.r,pwm.g)};
        }
        auto byte=[&](float value){return uint8_t(std::lround(std::clamp(value*c.brightness,0.f,1.f)*255));};
        std::array<uint8_t,3> rgb{byte(pwm.r),byte(pwm.g),byte(pwm.b)};
        for(int j=0;j<3;++j) bytes[i*3+j]=rgb[c.order[j]=='R'?0:c.order[j]=='G'?1:2];
    }
    return bytes;
}
std::vector<std::vector<uint8_t>> ddpPackets(std::span<const uint8_t> rgb,uint8_t sequence) {
    if(rgb.empty()||rgb.size()%3) throw std::runtime_error("Trame RGB vide ou incomplete.");
    std::vector<std::vector<uint8_t>> packets;
    constexpr size_t chunk=1440; // Fits a standard 1500-byte MTU including IP/UDP.
    for(size_t off=0;off<rgb.size();off+=chunk) {
        const auto len=std::min(chunk,rgb.size()-off);
        std::vector<uint8_t> p(10+len);
        p[0]=uint8_t(0x40|(off+len==rgb.size()?1:0)); // v1 + PUSH only on last fragment
        p[1]=sequence?uint8_t((sequence-1+packets.size())%15+1):0;
        p[2]=0x0B; p[3]=1; // Standard RGB, 8 bits/channel, display destination.
        for(int i=0;i<4;++i) p[4+i]=uint8_t(off>>(24-8*i));
        p[8]=uint8_t(len>>8); p[9]=uint8_t(len);
        std::copy_n(rgb.begin()+off,len,p.begin()+10); packets.push_back(std::move(p));
    }
    return packets;
}
std::vector<uint8_t> adalightPacket(std::span<const uint8_t> rgb) {
    if(rgb.empty()||rgb.size()%3||rgb.size()/3>65536) throw std::runtime_error("Trame Adalight invalide.");
    auto count=rgb.size()/3-1;
    std::vector<uint8_t> p{'A','d','a',uint8_t(count>>8),uint8_t(count),uint8_t((count>>8)^count^0x55)};
    p.insert(p.end(),rgb.begin(),rgb.end()); return p;
}
double serialMaxFps(int count,int baud) { return double(baud)/(10.0*(3.0*count+6)); }
FrameStats frameStats(std::span<const double> t,double now,double window) {
    FrameStats s;
    if(t.size()<2||!std::isfinite(now)||now-t.back()>2.5)return s;
    size_t first=t.size()-1;
    while(first>0&&t[first-1]>=t.back()-window)--first;
    const size_t inWindow=t.size()-first;
    if(inWindow>=2&&t.back()>t[first]){s.frames=inWindow;s.fps=double(inWindow-1)/(t.back()-t[first]);s.frameMs=1000.0/s.fps;}
    std::vector<double> intervals;intervals.reserve(t.size()-1);
    for(size_t i=1;i<t.size();++i)if(t[i]>t[i-1])intervals.push_back(t[i]-t[i-1]);
    if(intervals.size()>=20){
        const size_t index=size_t(std::ceil(intervals.size()*.99))-1;
        std::nth_element(intervals.begin(),intervals.begin()+index,intervals.end());
        s.lowFps=1.0/intervals[index];
    }
    return s;
}
std::vector<PixelRect> captureRegions(std::span<const Zone> zones,uint32_t width,uint32_t height,int rotation,uint32_t tile) {
    if(width==0||height==0||tile==0)throw std::runtime_error("Surface de capture invalide.");
    const std::vector<PixelRect> full{{0,0,width,height}};
    if(zones.empty())return full;
    const uint32_t columns=(width+tile-1)/tile,rows=(height+tile-1)/tile;
    std::vector<uint8_t> used(size_t(columns)*rows,0);
    // Same display-to-surface mapping as the reducer shader. Each mapping only swaps
    // and/or mirrors axes, so a zone box stays an axis-aligned box on the surface.
    auto map=[rotation](float u,float v){
        if(rotation==2)return std::pair{v,1-u};
        if(rotation==3)return std::pair{1-u,1-v};
        if(rotation==4)return std::pair{1-v,u};
        return std::pair{u,v};
    };
    for(const auto& z:zones){
        const auto a=map(z.left,z.top),b=map(z.right,z.bottom);
        const float u0=std::clamp(std::min(a.first,b.first),0.f,1.f),u1=std::clamp(std::max(a.first,b.first),0.f,1.f);
        const float v0=std::clamp(std::min(a.second,b.second),0.f,1.f),v1=std::clamp(std::max(a.second,b.second),0.f,1.f);
        // One pixel of margin on each side absorbs float rounding in the shader.
        const auto x0=uint32_t(std::max(0.0,std::floor(double(u0)*width)-1)),y0=uint32_t(std::max(0.0,std::floor(double(v0)*height)-1));
        const auto x1=uint32_t(std::min(double(width),std::floor(double(u1)*width)+2)),y1=uint32_t(std::min(double(height),std::floor(double(v1)*height)+2));
        for(uint32_t ty=y0/tile;ty<=(y1-1)/tile&&ty<rows;++ty)for(uint32_t tx=x0/tile;tx<=(x1-1)/tile&&tx<columns;++tx)used[size_t(ty)*columns+tx]=1;
    }
    // Merge horizontal runs of used tiles, then extend identical runs downward.
    std::vector<PixelRect> regions,open;
    for(uint32_t ty=0;ty<=rows;++ty){
        std::vector<std::pair<uint32_t,uint32_t>> runs;
        if(ty<rows)for(uint32_t tx=0;tx<columns;){
            if(!used[size_t(ty)*columns+tx]){++tx;continue;}
            const uint32_t start=tx;while(tx<columns&&used[size_t(ty)*columns+tx])++tx;runs.push_back({start,tx});
        }
        std::vector<PixelRect> next;
        for(const auto& run:runs){
            const uint32_t left=run.first*tile,right=std::min(width,run.second*tile);
            auto same=std::find_if(open.begin(),open.end(),[&](const PixelRect& r){return r.left==left&&r.right==right;});
            if(same!=open.end()){auto r=*same;r.bottom=std::min(height,(ty+1)*tile);next.push_back(r);open.erase(same);}
            else next.push_back({left,ty*tile,right,std::min(height,(ty+1)*tile)});
        }
        regions.insert(regions.end(),open.begin(),open.end());open=std::move(next);
    }
    uint64_t area=0;for(const auto& r:regions)area+=uint64_t(r.right-r.left)*(r.bottom-r.top);
    // Many small copies or near-full coverage: one full copy is cheaper for the GPU.
    if(regions.size()>16||area*10>uint64_t(width)*height*7)return full;
    return regions;
}
}
