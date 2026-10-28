#include "calibration.h"
#include <algorithm>
#include <chrono>
#include <windows.h>
namespace nl {
using namespace std::chrono;
namespace {
std::wstring errorText(const char* text){int size=MultiByteToWideChar(CP_UTF8,0,text,-1,nullptr,0);std::wstring value(size,0);MultiByteToWideChar(CP_UTF8,0,text,-1,value.data(),size);if(!value.empty())value.pop_back();return value;}
}
std::wstring LayoutOutput::status(){std::lock_guard lock(mutex_);return status_;}
void LayoutOutput::update(const Config& config,int selected,bool identify,int style,std::shared_ptr<const ReferenceImage> image){
    config.validate();if(selected<0||selected>=config.count())throw std::runtime_error("LED selectionnee invalide.");
    {std::lock_guard lock(mutex_);config_=config;selected_=selected;identify_=identify;style_=style;image_=std::move(image);++revision_;}changed_.notify_all();
}
void LayoutOutput::start(const Config& config,int selected,bool identify,int style,std::shared_ptr<const ReferenceImage> image){
    stop();update(config,selected,identify,style,std::move(image));
    {std::lock_guard lock(mutex_);status_=L"Ouverture du contrôleur…";}
    worker_=std::jthread([this,connection=config](std::stop_token stop){
        std::unique_ptr<Output> output;int lastCount=connection.count();
        try{
            output=std::make_unique<Output>(connection);
            const auto ready=steady_clock::now()+(connection.protocol==2?milliseconds(1500):milliseconds(0));
            {std::unique_lock lock(mutex_);changed_.wait_until(lock,ready,[&]{return stop.stop_requested();});}
            uint64_t sentRevision=UINT64_MAX;std::vector<uint8_t> frame;auto next=steady_clock::now();
            while(!stop.stop_requested()){
                Config current;int selected,style;bool identify;uint64_t revision;std::shared_ptr<const ReferenceImage> image;
                {std::lock_guard lock(mutex_);current=config_;selected=selected_;style=style_;identify=identify_;revision=revision_;image=image_;}
                const bool picture=style==3&&image&&!identify;
                if(sentRevision!=revision){frame=picture?imageTestFrame(*image,current):layoutTestFrame(current,selected,identify,std::min(style,2));sentRevision=revision;}
                // A smaller layout must also extinguish the old tail of the strip.
                lastCount=std::max(lastCount,current.count());frame.resize(size_t(lastCount)*3,0);output->send(frame);
                {std::lock_guard lock(mutex_);status_=connection.protocol==0?L"Simulation : aucun envoi physique.":identify?L"Repérage : seule la LED sélectionnée est blanche (35 % maximum).":picture?L"Couleurs de l'image envoyées aux LED avec tes réglages, comme en capture.":L"Couleurs du fond envoyées aux LED (35 % maximum).";}
                double fps=connection.protocol==2?std::min(20.,serialMaxFps(lastCount,connection.baud)*.8):20.;
                next=steady_clock::now()+duration_cast<steady_clock::duration>(duration<double>(1/fps));
                std::unique_lock lock(mutex_);changed_.wait_until(lock,next,[&]{return stop.stop_requested();});
            }
        }catch(const std::exception& e){std::lock_guard lock(mutex_);status_=L"Test interrompu : "+errorText(e.what());}
        if(output)try{output->blackout(lastCount);}catch(const std::exception& e){std::lock_guard lock(mutex_);status_=L"Extinction non confirmée : "+errorText(e.what());}
    });
}
void LayoutOutput::stop(){worker_.request_stop();changed_.notify_all();if(worker_.joinable())worker_.join();}
}
