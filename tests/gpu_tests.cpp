#include <winsock2.h>
#include <ws2tcpip.h>
#include "capture.h"
#include "output.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

using namespace std::chrono;
void require(bool condition,const char* what){if(!condition)throw std::runtime_error(what);}
std::vector<nl::Color> awaitResult(nl::Reducer& reducer){
    auto deadline=steady_clock::now()+seconds(5);std::vector<nl::Color> result;
    while(!reducer.poll(result)){if(steady_clock::now()>deadline)throw std::runtime_error("GPU readback timeout");std::this_thread::sleep_for(milliseconds(1));}return result;
}
void gpuReferenceTests(){
    nl::ComPtr<ID3D11Device> device;nl::ComPtr<ID3D11DeviceContext> context;D3D_FEATURE_LEVEL level;
    nl::check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,&level,&context),"Test WARP device");
    constexpr UINT width=96,height=64;
    std::vector<uint8_t> pixels(width*height*4);
    for(UINT y=0;y<height;++y)for(UINT x=0;x<width;++x){const auto i=4*(y*width+x);pixels[i]=uint8_t((x*7+y*3)%256);pixels[i+1]=uint8_t(y*4);pixels[i+2]=uint8_t(x*2);pixels[i+3]=255;}
    D3D11_TEXTURE2D_DESC desc{};desc.Width=width;desc.Height=height;desc.MipLevels=1;desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA initial{pixels.data(),width*4,0};nl::ComPtr<ID3D11Texture2D> texture;
    nl::check(device->CreateTexture2D(&desc,&initial,&texture),"Test texture");
    int checked=0;
    for(int averaging:{0,1})for(int samples:{64,256,1024})for(auto rotation:{DXGI_MODE_ROTATION_IDENTITY,DXGI_MODE_ROTATION_ROTATE90,DXGI_MODE_ROTATION_ROTATE180,DXGI_MODE_ROTATION_ROTATE270}){
        nl::Config c;c.top=9;c.right=5;c.bottom=7;c.left=3;c.samples=samples;c.cropX=.04f;c.cropY=.12f;c.averaging=averaging;
        nl::Reducer reducer(device.Get(),context.Get(),c);require(reducer.submit(texture.Get(),rotation),"GPU submit");
        auto result=awaitResult(reducer);auto zones=nl::makeZones(c);const int side=int(std::sqrt(samples));
        for(size_t z=0;z<zones.size();++z){nl::Color expected{};auto zone=zones[z];
            for(int i=0;i<samples;++i){float u=zone.left+(zone.right-zone.left)*((i%side+.5f)/side);float v=zone.top+(zone.bottom-zone.top)*((i/side+.5f)/side);
                const float old=u;if(rotation==DXGI_MODE_ROTATION_ROTATE90){u=v;v=1-old;}else if(rotation==DXGI_MODE_ROTATION_ROTATE180){u=1-u;v=1-v;}else if(rotation==DXGI_MODE_ROTATION_ROTATE270){u=1-v;v=old;}
                auto x=std::min(UINT(u*width),width-1),y=std::min(UINT(v*height),height-1);auto index=4*(y*width+x);
                auto sample=[&](uint8_t v){return averaging==0?nl::srgbToLinear(v/255.f):v/255.f;};
                expected.r+=sample(pixels[index])/samples;expected.g+=sample(pixels[index+1])/samples;expected.b+=sample(pixels[index+2])/samples;
            }
            if(averaging==1)expected={nl::srgbToLinear(expected.r),nl::srgbToLinear(expected.g),nl::srgbToLinear(expected.b)};
            require(std::abs(result[z].r-expected.r)<.0001f&&std::abs(result[z].g-expected.g)<.0001f&&std::abs(result[z].b-expected.b)<.0001f,"GPU/CPU color reference mismatch");++checked;
        }
    }
    // DXGI desktop capture uses BGRA, unlike the RGBA reference textures above.
    for(int averaging:{0,1})for(const auto rgb:std::vector<std::array<uint8_t,3>>{{255,0,0},{0,255,0},{0,0,255},{204,26,77},{255,255,255}}) {
        for(size_t i=0;i<pixels.size();i+=4){pixels[i]=rgb[2];pixels[i+1]=rgb[1];pixels[i+2]=rgb[0];pixels[i+3]=255;}
        desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;initial={pixels.data(),width*4,0};texture.Reset();
        nl::check(device->CreateTexture2D(&desc,&initial,&texture),"BGRA test texture");
        nl::Config bgra;bgra.averaging=averaging;nl::Reducer reducer(device.Get(),context.Get(),bgra);reducer.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY);
        const auto captured=awaitResult(reducer);
        for(const auto& v:captured)require(std::abs(v.r-nl::srgbToLinear(rgb[0]/255.f))<.0001f&&std::abs(v.g-nl::srgbToLinear(rgb[1]/255.f))<.0001f&&std::abs(v.b-nl::srgbToLinear(rgb[2]/255.f))<.0001f,"BGRA capture channel mismatch");
    }
    std::cout<<"PASS DXGI BGRA channel references: red, green, blue, mixed color, white\n";
    // Equal black/white areas distinguish display-space mean from light-energy mean.
    for(UINT y=0;y<height;++y)for(UINT x=0;x<width;++x){auto i=4*(y*width+x);pixels[i]=pixels[i+1]=pixels[i+2]=x<width/2?0:255;pixels[i+3]=255;}
    desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;initial={pixels.data(),width*4,0};texture.Reset();nl::check(device->CreateTexture2D(&desc,&initial,&texture),"Mixed luminance texture");
    for(int averaging:{0,1}){
        nl::Config mix;mix.top=1;mix.left=mix.right=mix.bottom=0;mix.customZones={{0,0,1,1}};mix.averaging=averaging;mix.brightness=1;mix.black=0;
        nl::Reducer reducer(device.Get(),context.Get(),mix);reducer.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY);auto colors=awaitResult(reducer);
        const float expected=averaging==0?.5f:nl::srgbToLinear(.5f);
        require(std::abs(colors[0].r-expected)<.0001f,"Mixed luminance reference");
        const auto bytes=nl::encode(colors,mix);require(std::abs(int(bytes[0])-(averaging==0?188:128))<=1,"End-to-end RGB has exactly one output transfer conversion");
    }
    // Dominant color: half grey road, half red neon. The weighted mean must match the
    // CPU reference and be redder than the plain mean.
    for(UINT y=0;y<height;++y)for(UINT x=0;x<width;++x){auto i=4*(y*width+x);const bool neon=x>=width/2;pixels[i]=neon?0:128;pixels[i+1]=neon?0:128;pixels[i+2]=neon?255:128;pixels[i+3]=255;}
    initial={pixels.data(),width*4,0};texture.Reset();nl::check(device->CreateTexture2D(&desc,&initial,&texture),"Dominance texture");
    float plainRed=0;
    for(float dominance:{0.f,.5f,1.f}){
        nl::Config dom;dom.top=1;dom.left=dom.right=dom.bottom=0;dom.customZones={{0,0,1,1}};dom.dominance=dominance;
        nl::Reducer reducer(device.Get(),context.Get(),dom);reducer.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY);auto colors=awaitResult(reducer);
        const float grey=nl::srgbToLinear(128/255.f),wGrey=1,wNeon=1+8*dominance;
        const float expectedR=(grey*wGrey+1*wNeon)/(wGrey+wNeon),expectedG=grey*wGrey/(wGrey+wNeon);
        require(std::abs(colors[0].r-expectedR)<.001f&&std::abs(colors[0].g-expectedG)<.001f,"Dominant color weighting reference");
        if(dominance==0)plainRed=colors[0].r;else require(colors[0].r>plainRed&&colors[0].g<grey/2,"Dominant color favors the colorful half");
    }
    std::cout<<"PASS GPU dominant color weighting (0, 50, 100 %)\n";
    // Black bars: 12.5 % letterbox. The GPU probe must equal its CPU twin, and once the
    // zones are mapped into the picture no LED reads the bars.
    for(UINT y=0;y<height;++y)for(UINT x=0;x<width;++x){auto i=4*(y*width+x);const bool bar=y<height/8||y>=height-height/8;pixels[i]=bar?0:50;pixels[i+1]=bar?0:100;pixels[i+2]=bar?0:200;pixels[i+3]=255;}
    initial={pixels.data(),width*4,0};texture.Reset();nl::check(device->CreateTexture2D(&desc,&initial,&texture),"Letterbox texture");
    for(auto rotation:{DXGI_MODE_ROTATION_IDENTITY,DXGI_MODE_ROTATION_ROTATE90}){
        auto sampler=[&](float u,float v){
            if(rotation==DXGI_MODE_ROTATION_ROTATE90){const float t=u;u=v;v=1-t;}
            const UINT x=std::min(UINT(u*width),width-1),y=std::min(UINT(v*height),height-1);const auto i=4*(y*width+x);
            return nl::Color{pixels[i+2]/255.f,pixels[i+1]/255.f,pixels[i]/255.f};};
        nl::Config film;film.top=4;film.right=2;film.bottom=4;film.left=2;film.blackBars=true;
        nl::Reducer reducer(device.Get(),context.Get(),film);reducer.submit(texture.Get(),rotation);awaitResult(reducer);
        std::vector<float> profile;require(reducer.takeProfile(profile),"Black bar profile delivered");
        const auto expected=nl::barProfile(sampler);
        for(size_t i=0;i<profile.size();++i)require(std::abs(profile[i]-expected[i])<1e-5f,"GPU black bar probe matches CPU");
        const auto bars=nl::detectBars(profile);
        if(rotation==DXGI_MODE_ROTATION_IDENTITY)require(std::abs(bars.top-.125f)<.004f&&std::abs(bars.bottom-.125f)<.004f&&bars.left==0&&bars.right==0,"GPU letterbox detected");
        nl::BarTracker tracker;const auto content=nl::contentArea(tracker.update(bars,10));
        reducer.setContent(content);reducer.submit(texture.Get(),rotation);const auto colors=awaitResult(reducer);
        const auto reference=nl::sampleZones(film,sampler,content);
        for(size_t z=0;z<colors.size();++z)require(std::abs(colors[z].r-reference[z].r)<1e-4f&&std::abs(colors[z].g-reference[z].g)<1e-4f&&std::abs(colors[z].b-reference[z].b)<1e-4f,"Zones mapped into the picture match CPU");
        if(rotation==DXGI_MODE_ROTATION_IDENTITY)for(const auto& c:colors)require(c.r>.5f,"No LED reads a black bar");
    }
    std::cout<<"PASS GPU black bar probe and zone mapping\n";
    nl::Config c;nl::Reducer ring(device.Get(),context.Get(),c);
    require(ring.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY),"ring 1");require(ring.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY),"ring 2");require(ring.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY),"ring 3");require(!ring.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY),"bounded GPU ring must drop");awaitResult(ring);
    std::vector<uint16_t> half(width*height*4,0x3c00);desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
    initial={half.data(),width*8,0};texture.Reset();nl::check(device->CreateTexture2D(&desc,&initial,&texture),"FP16 texture");
    nl::Reducer hdr(device.Get(),context.Get(),c);hdr.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY);auto result=awaitResult(hdr);
    require(std::abs(result[0].r-80.f/c.hdrWhite)<.0001f,"FP16 linear white reference");
    c.averaging=1;nl::Reducer hdrVisual(device.Get(),context.Get(),c);hdrVisual.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY);result=awaitResult(hdrVisual);require(std::abs(result[0].r-80.f/c.hdrWhite)<.0001f,"FP16 visual uniform white reference");
    std::cout<<"PASS GPU WARP: "<<checked<<" LED color references (2 methods x 3 precisions x 4 rotations), mixed brightness, bounded ring, FP16 white\n";
}
void udpTest(){
    const auto missing=nl::serialOpenError(L"COM987654",ERROR_FILE_NOT_FOUND);
    require(missing.find("port absent")!=std::string::npos&&missing.find("COM987654")!=std::string::npos,"Missing COM must identify absent port");
    const auto busy=nl::serialOpenError(L"COM987654",ERROR_ACCESS_DENIED);
    require(busy.find("acces refuse")!=std::string::npos&&busy.find("erreur Windows 5")!=std::string::npos,"Denied COM must preserve Windows error");
    WSADATA data;require(WSAStartup(MAKEWORD(2,2),&data)==0,"WSA init");
    struct Cleanup{SOCKET socket=INVALID_SOCKET;~Cleanup(){if(socket!=INVALID_SOCKET)closesocket(socket);WSACleanup();}} cleanup;
    cleanup.socket=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);require(cleanup.socket!=INVALID_SOCKET,"UDP receiver socket");
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(4048);addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    require(bind(cleanup.socket,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0,"Test requires localhost UDP 4048 free");
    DWORD timeout=1500;setsockopt(cleanup.socket,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<char*>(&timeout),sizeof(timeout));
    nl::Config c;c.protocol=1;c.host=L"127.0.0.1";nl::Output output(c);
    std::vector<uint8_t> bytes(2403);for(size_t i=0;i<bytes.size();++i)bytes[i]=uint8_t(i*3);
    output.send(bytes);auto expected=nl::ddpPackets(bytes,1);
    for(auto& packet:expected){std::vector<uint8_t> got(2000);auto n=recv(cleanup.socket,reinterpret_cast<char*>(got.data()),int(got.size()),0);require(n>0,"DDP loopback receive");got.resize(n);require(got==packet,"DDP wire bytes mismatch");}
    output.blackout(c.count());
    std::vector<uint8_t> black(2000);const auto n=recv(cleanup.socket,reinterpret_cast<char*>(black.data()),int(black.size()),0);
    require(n>0,"Blackout packet missing");black.resize(n);
    require(black==nl::ddpPackets(std::vector<uint8_t>(size_t(c.count())*3,0),3)[0],"Blackout must send zero RGB for every LED");
    std::cout<<"PASS real UDP loopback: fragmented DDP, headers, sequence, payload\n";
}
void captureSmoke(int secondsToRun){
    auto list=nl::screens();require(!list.empty(),"No attached screen for capture test");
    DXGI_ADAPTER_DESC1 adapter{};list[0].adapter->GetDesc1(&adapter);
    char description[512]{};WideCharToMultiByte(CP_UTF8,0,adapter.Description,-1,description,512,nullptr,nullptr);
    std::cout<<"Desktop test adapter: "<<description<<"\n";
    nl::Config c;nl::Capture capture(c);auto start=steady_clock::now();int updates=0;double maxMs=0,totalMs=0;std::vector<nl::Color> colors;
    while(steady_clock::now()-start<seconds(secondsToRun)){
        auto t=steady_clock::now();if(capture.tick(colors))++updates;
        auto ms=duration<double,std::milli>(steady_clock::now()-t).count();totalMs+=ms;maxMs=std::max(maxMs,ms);
        std::this_thread::sleep_until(t+milliseconds(16));
    }
    require(updates>0,"No colors captured from real screen");
    std::cout<<"PASS real desktop capture: "<<updates<<" updates, "<<c.count()<<" LEDs, CPU time sum "<<totalMs<<" ms, worst call "<<maxMs<<" ms. Not a game FPS benchmark.\n";
}
int main(int argc,char** argv){try{
    gpuReferenceTests();udpTest();if(argc>1&&std::string(argv[1])=="--capture")captureSmoke(5);return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
