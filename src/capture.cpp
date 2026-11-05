#include "capture.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace nl {
void check(HRESULT hr,const char* op) {
    if(FAILED(hr)) {char message[240]; std::snprintf(message,sizeof(message),"%s (0x%08lX)",op,static_cast<unsigned long>(hr)); throw std::runtime_error(message);}
}
std::vector<Screen> screens() {
    ComPtr<IDXGIFactory1> factory; check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Enumeration des ecrans");
    std::vector<Screen> list;
    for(UINT a=0;;++a) {
        ComPtr<IDXGIAdapter1> adapter;
        const auto ar=factory->EnumAdapters1(a,&adapter);
        if(ar==DXGI_ERROR_NOT_FOUND) break; check(ar,"Enumeration GPU");
        for(UINT o=0;;++o) {
            Screen s; s.adapter=adapter;
            auto r=adapter->EnumOutputs(o,&s.output);
            if(r==DXGI_ERROR_NOT_FOUND) break; check(r,"Enumeration sortie");
            check(s.output->GetDesc(&s.desc),"Description ecran");
            if(s.desc.AttachedToDesktop) list.push_back(std::move(s));
        }
    }
    return list;
}
static constexpr char shaderSource[]=R"hlsl(
Texture2D<float4> image : register(t0);
StructuredBuffer<float4> zones : register(t1);
RWStructuredBuffer<float4> colors : register(u0);
cbuffer Settings : register(b0) { uint width; uint height; uint rotation; uint samples; uint hdr; float whiteNits; uint averaging; float dominance; float4 content; uint profileBase; uint3 padding; };
// Desktop Duplication surfaces remain unrotated. Convert display UV to surface UV.
float2 toSurface(float2 uv) {
    if(rotation==2) return float2(uv.y,1-uv.x);
    if(rotation==3) return 1-uv;
    if(rotation==4) return float2(1-uv.y,uv.x);
    return uv;
}
// xyz: weighted color sum, w: weight sum.
groupshared float4 sums[64];
float3 toLinear(float3 v) {
    return float3(v.r<=0.04045?v.r/12.92:pow((v.r+0.055)/1.055,2.4),
                  v.g<=0.04045?v.g/12.92:pow((v.g+0.055)/1.055,2.4),
                  v.b<=0.04045?v.b/12.92:pow((v.b+0.055)/1.055,2.4));
}
float3 toSrgb(float3 v) {
    v=saturate(v);
    return float3(v.r<=0.0031308?12.92*v.r:1.055*pow(v.r,1.0/2.4)-0.055,
                  v.g<=0.0031308?12.92*v.g:1.055*pow(v.g,1.0/2.4)-0.055,
                  v.b<=0.0031308?12.92*v.b:1.055*pow(v.b,1.0/2.4)-0.055);
}
[numthreads(64,1,1)]
void main(uint3 group:SV_GroupID, uint lane:SV_GroupIndex) {
    float4 zone=zones[group.x];
    uint side=samples==64?8:samples==256?16:32;
    float4 sum=0;
    for(uint i=lane;i<samples;i+=64) {
        float2 uv=lerp(zone.xy,zone.zw,(float2(i%side,i/side)+0.5)/side);
        // Zones are defined on the whole screen; black bars shrink them into the picture.
        uv=toSurface(content.xy+uv*content.zw);
        uint2 p=min(uint2(uv*float2(width,height)),uint2(width-1,height-1));
        float3 value=max(image.Load(int3(p,0)).rgb,0);
        if(hdr!=0) {
            // scRGB uses 1.0 = 80 nits. Luminance-preserving shoulder, experimental.
            value*=80.0/whiteNits;
            float peak=max(value.r,max(value.g,value.b));
            value/=max(1.0,peak);
            if(averaging==1)value=toSrgb(value);
        } else if(averaging==0)value=toLinear(value);
        // Dominant color: colorful pixels (max - min channel) weigh up to 9x more
        // than grey ones, so a neon sign is not washed out by the road around it.
        // dominance = 0 gives the plain mean.
        float weight=1+8*dominance*(max(value.r,max(value.g,value.b))-min(value.r,min(value.g,value.b)));
        sum+=float4(value*weight,weight);
    }
    sums[lane]=sum;
    GroupMemoryBarrierWithGroupSync();
    for(uint stride=32;stride>0;stride/=2) {
        if(lane<stride) sums[lane]+=sums[lane+stride];
        GroupMemoryBarrierWithGroupSync();
    }
    if(lane==0) {
        float3 mean=sums[0].xyz/sums[0].w;
        // Both algorithms return linear RGB to the same contrast/calibration pipeline.
        if(averaging==1)mean=toLinear(mean);
        colors[group.x]=float4(mean,1);
    }
}
// Black bar probe: 4 sides x 128 lines from the edge to 30 % of the screen, each the
// brightest of 24 points over the middle 80 % (same positions as nl::barProbe).
// One group handles 4 lines with 32 lanes each; results follow the zone colors.
groupshared float peaks[128];
[numthreads(128,1,1)]
void bars(uint3 group:SV_GroupID, uint lane:SV_GroupIndex) {
    uint probe=group.x*4+lane/32, j=lane%32;
    float peak=0;
    if(j<24) {
        uint edge=probe/128, k=probe%128;
        float t=(k+0.5)/128*0.3, s=0.1+0.8*(j+0.5)/24;
        float2 uv=edge==0?float2(s,t):edge==1?float2(s,1-t):edge==2?float2(t,s):float2(1-t,s);
        uv=toSurface(uv);
        uint2 p=min(uint2(uv*float2(width,height)),uint2(width-1,height-1));
        float3 v=max(image.Load(int3(p,0)).rgb,0);
        if(hdr!=0) v=toSrgb(v*80.0/whiteNits); // Display-referred, like SDR pixels.
        peak=max(v.r,max(v.g,v.b));
    }
    peaks[lane]=peak;
    GroupMemoryBarrierWithGroupSync();
    for(uint stride=16;stride>0;stride/=2) {
        if(j<stride) peaks[lane]=max(peaks[lane],peaks[lane+stride]);
        GroupMemoryBarrierWithGroupSync();
    }
    if(lane==0) colors[profileBase+group.x]=float4(peaks[0],peaks[32],peaks[64],peaks[96]);
}
)hlsl";
static ComPtr<ID3DBlob> compile(const char* entry) {
    ComPtr<ID3DBlob> compiled,errors;
    const auto hr=D3DCompile(shaderSource,sizeof(shaderSource)-1,"Nullight reducer",nullptr,nullptr,entry,"cs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&compiled,&errors);
    if(FAILED(hr)&&errors)throw std::runtime_error(static_cast<const char*>(errors->GetBufferPointer()));
    check(hr,"Compilation du calcul GPU");return compiled;
}
// Compile once per process, including across display/capture reconnections.
static ID3DBlob* compiledShader() { static auto code=compile("main"); return code.Get(); }
static ID3DBlob* compiledBarShader() { static auto code=compile("bars"); return code.Get(); }
constexpr UINT barGroups=4*barLines/4; // float4 results appended after the zone colors.
Reducer::Reducer(ID3D11Device* device,ID3D11DeviceContext* context,const Config& c):device_(device),context_(context),config_(c) {
    auto zones=makeZones(c);
    const auto code=compiledShader();
    check(device_->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&shader_),"Creation du calcul GPU");
    if(c.blackBars){const auto bars=compiledBarShader();check(device_->CreateComputeShader(bars->GetBufferPointer(),bars->GetBufferSize(),nullptr,&barShader_),"Creation de la detection des bandes noires");}
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth=UINT(zones.size()*sizeof(Zone)); bd.Usage=D3D11_USAGE_IMMUTABLE;
    bd.BindFlags=D3D11_BIND_SHADER_RESOURCE; bd.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; bd.StructureByteStride=sizeof(Zone);
    D3D11_SUBRESOURCE_DATA data{zones.data(),0,0};
    check(device_->CreateBuffer(&bd,&data,&zones_),"Zones GPU");
    check(device_->CreateShaderResourceView(zones_.Get(),nullptr,&zoneView_),"Vue zones GPU");
    bd.Usage=D3D11_USAGE_DEFAULT; bd.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
    bd.ByteWidth=UINT((zones.size()+(c.blackBars?barGroups:0))*sizeof(float)*4);
    check(device_->CreateBuffer(&bd,nullptr,&result_),"Resultat GPU");
    check(device_->CreateUnorderedAccessView(result_.Get(),nullptr,&resultView_),"Vue resultat GPU");
    bd.BindFlags=0; bd.Usage=D3D11_USAGE_STAGING; bd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    bd.MiscFlags=0; bd.StructureByteStride=0;
    for(auto& s:slots_) check(device_->CreateBuffer(&bd,nullptr,&s.buffer),"Lecture asynchrone GPU");
    bd={}; bd.ByteWidth=64; bd.Usage=D3D11_USAGE_DEFAULT; bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    check(device_->CreateBuffer(&bd,nullptr,&constants_),"Parametres GPU");
}
bool Reducer::submit(ID3D11Texture2D* texture,DXGI_MODE_ROTATION rotation) {
    auto slot=std::find_if(slots_.begin(),slots_.end(),[](const auto& s){return s.serial==0;});
    if(slot==slots_.end()) return false; // Bounded ring: never wait for the game GPU.
    D3D11_TEXTURE2D_DESC desc{}; texture->GetDesc(&desc);
    D3D11_TEXTURE2D_DESC old{}; if(input_) input_->GetDesc(&old);
    if(!input_||old.Width!=desc.Width||old.Height!=desc.Height||old.Format!=desc.Format) {
        inputView_.Reset(); input_.Reset();
        auto copy=desc; copy.BindFlags=D3D11_BIND_SHADER_RESOURCE; copy.Usage=D3D11_USAGE_DEFAULT;
        copy.CPUAccessFlags=0; copy.MiscFlags=0;
        check(device_->CreateTexture2D(&copy,nullptr,&input_),"Texture de capture GPU");
        check(device_->CreateShaderResourceView(input_.Get(),nullptr,&inputView_),"Vue de capture GPU");
    }
    const bool contentChanged=content_.left!=regionContent_.left||content_.top!=regionContent_.top||content_.right!=regionContent_.right||content_.bottom!=regionContent_.bottom;
    if(regions_.empty()||contentChanged||regionWidth_!=desc.Width||regionHeight_!=desc.Height||regionRotation_!=rotation) {
        const auto zones=mapToContent(makeZones(config_),content_);
        regions_=captureRegions(zones,desc.Width,desc.Height,int(rotation));
        const bool full=regions_.size()==1&&regions_[0].right==desc.Width&&regions_[0].bottom==desc.Height;
        // The bar probe reads thin lines across the screen: copy them too (3 px each).
        if(barShader_&&!full)for(const auto& r:barDetectionRegions(desc.Width,desc.Height,int(rotation)))regions_.push_back(r);
        regionWidth_=desc.Width; regionHeight_=desc.Height; regionRotation_=rotation; regionContent_=content_;
    }
    // Copy only the screen borders the zones read. Pixels outside these regions are
    // never sampled, so the rest of input_ may hold stale data.
    if(regions_.size()==1&&regions_[0].left==0&&regions_[0].top==0&&regions_[0].right==desc.Width&&regions_[0].bottom==desc.Height)
        context_->CopyResource(input_.Get(),texture);
    else for(const auto& r:regions_) {
        const D3D11_BOX box{r.left,r.top,0,r.right,r.bottom,1};
        context_->CopySubresourceRegion(input_.Get(),0,r.left,r.top,0,texture,0,&box);
    }
    struct Constants {UINT width,height,rotation,samples,hdr; float white;UINT averaging;float dominance;float content[4];UINT profileBase,padding[3];};
    static_assert(sizeof(Constants)==64);
    Constants c{desc.Width,desc.Height,UINT(rotation),UINT(config_.samples),desc.Format==DXGI_FORMAT_R16G16B16A16_FLOAT?1u:0u,config_.hdrWhite,UINT(config_.averaging),config_.dominance,
                {content_.left,content_.top,content_.right-content_.left,content_.bottom-content_.top},UINT(config_.count()),{0,0,0}};
    context_->UpdateSubresource(constants_.Get(),0,nullptr,&c,0,0);
    ID3D11ShaderResourceView* srvs[]{inputView_.Get(),zoneView_.Get()};
    auto uav=resultView_.Get(); auto cb=constants_.Get();
    context_->CSSetShader(shader_.Get(),nullptr,0); context_->CSSetShaderResources(0,2,srvs);
    context_->CSSetUnorderedAccessViews(0,1,&uav,nullptr); context_->CSSetConstantBuffers(0,1,&cb);
    context_->Dispatch(UINT(config_.count()),1,1);
    if(barShader_){context_->CSSetShader(barShader_.Get(),nullptr,0);context_->Dispatch(barGroups,1,1);}
    ID3D11ShaderResourceView* emptyViews[2]{}; ID3D11UnorderedAccessView* emptyUav=nullptr;
    context_->CSSetShaderResources(0,2,emptyViews); context_->CSSetUnorderedAccessViews(0,1,&emptyUav,nullptr);
    context_->CopyResource(slot->buffer.Get(),result_.Get()); slot->serial=++serial_;
    context_->Flush(); // Submit to the driver; this does not wait for GPU completion.
    return true;
}
bool Reducer::poll(std::vector<Color>& colors) {
    bool updated=false;
    // Serial check prevents a recycled older slot overwriting a newer delivered frame.
    for(auto& s:slots_) if(s.serial) {
        D3D11_MAPPED_SUBRESOURCE map{};
        const auto hr=context_->Map(s.buffer.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&map);
        if(hr==DXGI_ERROR_WAS_STILL_DRAWING) continue;
        check(hr,"Lecture resultat GPU");
        if(s.serial>delivered_) {
            colors.resize(config_.count()); const float* v=static_cast<const float*>(map.pData);
            for(size_t i=0;i<colors.size();++i) colors[i]={v[i*4],v[i*4+1],v[i*4+2]};
            if(barShader_){profile_.assign(v+colors.size()*4,v+colors.size()*4+4*barLines);profileFresh_=true;}
            delivered_=s.serial; updated=true;
        }
        context_->Unmap(s.buffer.Get(),0); s.serial=0;
    }
    return updated;
}
Capture::Capture(const Config& c) {
    const auto list=screens();
    if(size_t(c.monitor)>=list.size()) throw std::runtime_error("Ecran indisponible. Actualisez la liste.");
    const auto& screen=list[c.monitor];
    D3D_FEATURE_LEVEL level;
    D3D_FEATURE_LEVEL requested[]{D3D_FEATURE_LEVEL_11_0};
    check(D3D11CreateDevice(screen.adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,requested,1,D3D11_SDK_VERSION,&device_,&level,&context_),"Initialisation Direct3D 11");
    // Let the game's GPU work run first. Negative priorities need no privilege; a busy
    // GPU only delays LED frames (the reducer ring never waits), never the game.
    ComPtr<IDXGIDevice> dxgiDevice;
    if(SUCCEEDED(device_.As(&dxgiDevice))) dxgiDevice->SetGPUThreadPriority(-5);
    ComPtr<IDXGIOutput5> output5;
    if(SUCCEEDED(screen.output.As(&output5))) {
        DXGI_FORMAT formats[]{DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_FORMAT_R16G16B16A16_FLOAT};
        const auto result=output5->DuplicateOutput1(device_.Get(),0,2,formats,&duplication_);
        if(FAILED(result)&&result!=DXGI_ERROR_UNSUPPORTED&&result!=E_INVALIDARG) check(result,"Capture DXGI");
    }
    if(!duplication_) {
        ComPtr<IDXGIOutput1> output1; check(screen.output.As(&output1),"Capture DXGI indisponible");
        check(output1->DuplicateOutput(device_.Get(),&duplication_),"Capture DXGI indisponible sur cette session ou cet ecran");
    }
    DXGI_OUTDUPL_DESC desc{}; duplication_->GetDesc(&desc); rotation_=desc.Rotation;
    reducer_=std::make_unique<Reducer>(device_.Get(),context_.Get(),c);
    detectBars_=c.blackBars;
}
bool Reducer::takeProfile(std::vector<float>& profile) {
    if(!profileFresh_)return false;
    profile=profile_;profileFresh_=false;return true;
}
void Capture::followBars() {
    if(!detectBars_||!reducer_->takeProfile(profile_))return;
    LARGE_INTEGER now{},frequency{};QueryPerformanceCounter(&now);QueryPerformanceFrequency(&frequency);
    const float seconds=lastProfile_.QuadPart?float(double(now.QuadPart-lastProfile_.QuadPart)/double(frequency.QuadPart)):0.f;
    lastProfile_=now;
    reducer_->setContent(contentArea(bars_.update(detectBars(profile_),std::min(seconds,.5f))));
}
bool Capture::collect(std::vector<Color>& colors) { const bool fresh=reducer_->poll(colors); followBars(); return fresh; }
bool Capture::tick(std::vector<Color>& colors,bool* submitted) {
    if(submitted) *submitted=false;
    bool changed=reducer_->poll(colors);
    followBars();
    ComPtr<IDXGIResource> resource; DXGI_OUTDUPL_FRAME_INFO info{};
    const auto hr=duplication_->AcquireNextFrame(0,&info,&resource);
    if(hr==DXGI_ERROR_WAIT_TIMEOUT) return changed;
    check(hr,"Capture interrompue, reconnexion");
    struct Release { IDXGIOutputDuplication* p; ~Release(){p->ReleaseFrame();} } release{duplication_.Get()};
    presented_+=info.AccumulatedFrames;
    if(info.LastPresentTime.QuadPart!=0) {
        ComPtr<ID3D11Texture2D> texture; check(resource.As(&texture),"Texture DXGI");
        const bool sent=reducer_->submit(texture.Get(),rotation_);
        if(submitted) *submitted=sent;
    }
    return changed;
}
}
