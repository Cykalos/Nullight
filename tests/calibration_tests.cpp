#include <winsock2.h>
#include <ws2tcpip.h>
#include "calibration.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
using namespace std::chrono;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){try{
    WSADATA data{};check(WSAStartup(MAKEWORD(2,2),&data)==0,"winsock");
    struct Receiver{SOCKET socket=INVALID_SOCKET;~Receiver(){if(socket!=INVALID_SOCKET)closesocket(socket);WSACleanup();}} receiver;
    receiver.socket=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);check(receiver.socket!=INVALID_SOCKET,"socket");
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(4048);address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    check(bind(receiver.socket,reinterpret_cast<sockaddr*>(&address),sizeof(address))==0,"UDP 4048 must be free");DWORD timeout=1500;setsockopt(receiver.socket,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<char*>(&timeout),sizeof(timeout));
    nl::Config config;config.top=2;config.right=config.left=0;config.bottom=2;config.offset=3;config.reverse=true;config.protocol=1;config.host=L"127.0.0.1";config.brightness=.35f;
    auto receive=[&]{std::vector<uint8_t> packet(2000);int n=recv(receiver.socket,reinterpret_cast<char*>(packet.data()),int(packet.size()),0);check(n==22,"four-LED DDP packet length");return std::vector<uint8_t>(packet.begin()+10,packet.begin()+n);};
    nl::LayoutOutput output;output.start(config,1,true,0);auto frame=receive();check(frame==nl::layoutTestFrame(config,1,true,0),"physical identification over real UDP");
    output.update(config,3,false,1);bool receivedChange=false;for(int i=0;i<8&&!receivedChange;++i)receivedChange=receive()==nl::layoutTestFrame(config,3,false,1);check(receivedChange,"live update without reopening receiver");
    auto smaller=config;smaller.top=1;smaller.bottom=1;smaller.offset=1;output.update(smaller,0,true,0);auto smallerExpected=nl::layoutTestFrame(smaller,0,true,0);smallerExpected.resize(12,0);bool tailOff=false;for(int i=0;i<8&&!tailOff;++i)tailOff=receive()==smallerExpected;check(tailOff,"reducing count extinguishes old trailing LEDs");
    output.stop();bool black=false;for(int i=0;i<8&&!black;++i){auto p=receive();black=std::all_of(p.begin(),p.end(),[](uint8_t v){return v==0;});}check(black,"calibration stop sends black");
    config.protocol=2;config.serial=L"COM987654";output.start(config,0,true,0);auto deadline=steady_clock::now()+seconds(2);while(output.status().find(L"COM987654")==std::wstring::npos&&steady_clock::now()<deadline)std::this_thread::sleep_for(milliseconds(10));check(output.status().find(L"COM987654")!=std::wstring::npos,"asynchronous missing-port error visible");output.stop();
    std::cout<<"PASS calibration worker: live UDP payload, physical index, blackout, missing port\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
