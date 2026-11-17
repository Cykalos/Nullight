#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include "output.h"
#include <stdexcept>

namespace nl {
std::vector<std::wstring> serialPorts() {
    std::vector<std::wstring> ports;
    wchar_t target[2048];
    for(int i=1;i<=256;++i) {
        auto name=L"COM"+std::to_wstring(i);
        if(QueryDosDeviceW(name.c_str(),target,2048)) ports.push_back(std::move(name));
    }
    return ports;
}
std::string serialOpenError(const std::wstring& port,unsigned long error) {
    auto ascii=[](const std::wstring& value){std::string result;for(auto ch:value)result.push_back(static_cast<char>(ch));return result;};
    const auto name=ascii(port);
    auto message=name+" : ";
    if(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND) {
        message+="port absent ou debranche. Ports detectes : ";
        const auto ports=serialPorts();
        if(ports.empty())message+="aucun";
        for(const auto& p:ports) message+=ascii(p)+" ";
        message+=". Choisissez le port de votre controleur.";
    } else if(error==ERROR_ACCESS_DENIED||error==ERROR_SHARING_VIOLATION) {
        message+="acces refuse ou port deja ouvert par un autre programme. Verifiez les applications et services utilisant ce port.";
    } else message+="ouverture impossible. Verifiez le branchement et le pilote USB.";
    return message+" (erreur Windows "+std::to_string(error)+")";
}
struct Output::Impl {
    SOCKET socket=INVALID_SOCKET;
    HANDLE port=INVALID_HANDLE_VALUE;
    HANDLE event=nullptr;
    sockaddr_in address{};
    uint8_t sequence=0;
    int protocol=0;
    bool winsock=false;
    ~Impl() {
        if(port!=INVALID_HANDLE_VALUE) {CancelIoEx(port,nullptr);CloseHandle(port);}
        if(event) CloseHandle(event);
        if(socket!=INVALID_SOCKET) closesocket(socket);
        if(winsock) WSACleanup();
    }
};
Output::Output(const Config& c):impl_(std::make_unique<Impl>()) {
    c.validate(); impl_->protocol=c.protocol;
    if(c.protocol==1) {
        WSADATA data{}; if(WSAStartup(MAKEWORD(2,2),&data)) throw std::runtime_error("Initialisation reseau impossible.");
        impl_->winsock=true;
        impl_->socket=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(impl_->socket==INVALID_SOCKET) throw std::runtime_error("Creation du socket DDP impossible.");
        u_long nonblock=1;
        if(ioctlsocket(impl_->socket,FIONBIO,&nonblock)) throw std::runtime_error("Mode reseau non bloquant indisponible.");
        impl_->address.sin_family=AF_INET; impl_->address.sin_port=htons(4048);
        if(InetPtonW(AF_INET,c.host.c_str(),&impl_->address.sin_addr)!=1) throw std::runtime_error("DDP : entrez une adresse IPv4, par exemple 192.168.1.50.");
    } else if(c.protocol==2) {
        auto path=L"\\\\.\\"+c.serial;
        // A driver left in a bad state can refuse its settings once and accept them
        // after the port is reopened: three attempts, the later ones from a clean DCB.
        DWORD failure=0;const char* step="";
        for(int attempt=0;attempt<3;++attempt) {
            if(attempt){Sleep(300);}
            impl_->port=CreateFileW(path.c_str(),GENERIC_WRITE|GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr);
            if(impl_->port==INVALID_HANDLE_VALUE) {
                const auto error=GetLastError();
                throw std::runtime_error(serialOpenError(c.serial,error));
            }
            DWORD errors=0;COMSTAT status{};
            ClearCommError(impl_->port,&errors,&status);
            PurgeComm(impl_->port,PURGE_TXABORT|PURGE_RXABORT|PURGE_TXCLEAR|PURGE_RXCLEAR);
            DCB dcb{}; dcb.DCBlength=sizeof(dcb);
            if(attempt==0&&!GetCommState(impl_->port,&dcb)){failure=GetLastError();step="lecture des reglages";CloseHandle(impl_->port);impl_->port=INVALID_HANDLE_VALUE;continue;}
            if(attempt>0){dcb=DCB{};dcb.DCBlength=sizeof(dcb);dcb.XonLim=2048;dcb.XoffLim=512;dcb.XonChar=0x11;dcb.XoffChar=0x13;}
            dcb.BaudRate=DWORD(c.baud); dcb.ByteSize=8; dcb.Parity=NOPARITY; dcb.StopBits=ONESTOPBIT;
            dcb.fBinary=TRUE; dcb.fParity=FALSE; dcb.fOutxCtsFlow=FALSE; dcb.fOutxDsrFlow=FALSE;
            dcb.fDtrControl=DTR_CONTROL_DISABLE; dcb.fDsrSensitivity=FALSE; dcb.fOutX=FALSE;dcb.fInX=FALSE;
            dcb.fRtsControl=RTS_CONTROL_DISABLE; dcb.fAbortOnError=FALSE;
            COMMTIMEOUTS timeout{}; timeout.WriteTotalTimeoutConstant=100;
            if(!SetCommState(impl_->port,&dcb)){failure=GetLastError();step="debit refuse";}
            else if(!SetCommTimeouts(impl_->port,&timeout)){failure=GetLastError();step="delai refuse";}
            else if(!SetupComm(impl_->port,16384,16384)){failure=GetLastError();step="tampons refuses";}
            else {failure=0;break;}
            CloseHandle(impl_->port);impl_->port=INVALID_HANDLE_VALUE;
        }
        if(failure) {
            std::string port;for(auto ch:c.serial)port.push_back(char(ch));
            throw OutputUnavailable(port+" : le pilote USB ne repond plus ("+step+", erreur Windows "+std::to_string(failure)+
                "). Debranchez puis rebranchez le cable USB du controleur LED.");
        }
        PurgeComm(impl_->port,PURGE_RXCLEAR|PURGE_TXCLEAR);
        impl_->event=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(!impl_->event) throw std::runtime_error("Evenement USB indisponible.");
    }
}
Output::~Output()=default;
void Output::blackout(int count) {
    if(count<1||count>4096)throw std::runtime_error("Nombre de LED invalide pour l'extinction.");
    send(std::vector<uint8_t>(size_t(count)*3,0));
    if(impl_->protocol==2) {
        // Write completion may only mean bytes entered the driver queue. Let it drain
        // before closing the handle; never use an unbounded FlushFileBuffers here.
        const auto deadline=GetTickCount64()+1000;
        for(;;) {
            COMSTAT status{};DWORD errors=0;
            if(!ClearCommError(impl_->port,&errors,&status))throw std::runtime_error("Extinction : etat USB inaccessible.");
            if(status.cbOutQue==0)break;
            if(GetTickCount64()>=deadline)throw std::runtime_error("Extinction : la file USB ne se vide pas. Verifiez le controleur.");
            Sleep(5);
        }
        Sleep(20); // Allow the last USB transfer to reach the receiver before closing.
    }
}
void Output::send(std::span<const uint8_t> rgb) {
    if(impl_->protocol==1) {
        const auto packets=ddpPackets(rgb,uint8_t(impl_->sequence%15+1));
        impl_->sequence=packets.back()[1];
        for(const auto& p:packets) {
            auto sent=sendto(impl_->socket,reinterpret_cast<const char*>(p.data()),int(p.size()),0,reinterpret_cast<sockaddr*>(&impl_->address),sizeof(impl_->address));
            if(sent!=int(p.size())) throw std::runtime_error("Envoi DDP impossible ou reseau sature.");
        }
    } else if(impl_->protocol==2) {
        auto packet=adalightPacket(rgb);
        OVERLAPPED overlapped{}; overlapped.hEvent=impl_->event; ResetEvent(impl_->event);
        DWORD written=0;
        auto ok=WriteFile(impl_->port,packet.data(),DWORD(packet.size()),&written,&overlapped);
        if(!ok&&GetLastError()!=ERROR_IO_PENDING) throw std::runtime_error("Erreur d'ecriture USB.");
        if(!ok) {
            auto wait=WaitForSingleObject(impl_->event,100);
            if(wait!=WAIT_OBJECT_0) {
                CancelIoEx(impl_->port,&overlapped);
                GetOverlappedResult(impl_->port,&overlapped,&written,TRUE); // Reap cancelled I/O before freeing its memory.
                PurgeComm(impl_->port,PURGE_TXABORT|PURGE_TXCLEAR);
                throw std::runtime_error("USB trop lent ou deconnecte : reduisez la cadence / verifiez le debit.");
            }
            if(!GetOverlappedResult(impl_->port,&overlapped,&written,FALSE)) throw std::runtime_error("Transfert USB interrompu.");
        }
        if(written!=packet.size()) throw std::runtime_error("Trame USB incomplete : reconnexion.");
    }
}
}
