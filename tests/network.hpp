#pragma once
#include "../src/win.hpp"
namespace it::testing {
struct LocalSocket {
    SOCKET s=INVALID_SOCKET;
    explicit LocalSocket(SOCKET h=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP)):s(h){}
    ~LocalSocket(){if(s!=INVALID_SOCKET)closesocket(s);}
    LocalSocket(const LocalSocket&)=delete;
    bool readable(){
        fd_set set{};FD_ZERO(&set);FD_SET(s,&set);timeval t{5,0};
        return select(0,&set,nullptr,nullptr,&t)>0;
    }
};
inline sockaddr_in loopback(unsigned short port){
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(port);address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);return address;
}
inline int receiveTestData(const fs::path&area){
    WSADATA data{};if(WSAStartup(MAKEWORD(2,2),&data))return 1;
    unsigned short port=0;std::ifstream(area/L"port.txt")>>port;if(!port)return 2;
    auto addr=loopback(port);LocalSocket client;
    if(connect(client.s,(sockaddr*)&addr,sizeof(addr))!=0||!client.readable())return 3;
    char message[128]{};int n=recv(client.s,message,sizeof(message),0);
    if(n!=14||std::string(message,n)!="sample-payload")return 4;
    auto file=area/L"sample.tmp";
    std::ofstream(file,std::ios::binary).write(message,n);
    fs::rename(file,area/L"download.dat");
    return 0;
}
}
