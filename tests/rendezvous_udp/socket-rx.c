#define _GNU_SOURCE
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
ssize_t recvfrom(int fd, void *buf, size_t size, int flags, struct sockaddr *addr, socklen_t *len) {
    static ssize_t (*actual)(int,void*,size_t,int,struct sockaddr*,socklen_t*);
    if (!actual) actual = dlsym(RTLD_NEXT,"recvfrom");
    ssize_t n = actual(fd,buf,size,flags,addr,len);
    int saved = errno;
    if (n > 0 && addr && len && *len >= sizeof(struct sockaddr_in) && addr->sa_family == AF_INET) {
        struct sockaddr_in *a=(struct sockaddr_in*)addr;
        uint32_t ip = ntohl(a->sin_addr.s_addr);
        if ((ip & 0xffffff00u) == 0x0a4df000u) {
            struct sockaddr_in local;
            socklen_t l=sizeof(local);
            if (getsockname(fd,(struct sockaddr*)&local,&l)==0) {
                uint64_t tag=14695981039346656037ULL;
                for (ssize_t i=0;i<n;i++) tag=(tag^((unsigned char*)buf)[i])*1099511628211ULL;
                fprintf(stderr,"SOCKET_RX %s:%u local_port=%u bytes=%zd tag=%016llx\n",inet_ntoa(a->sin_addr),ntohs(a->sin_port),ntohs(local.sin_port),n,(unsigned long long)tag);
            }
        }
    }
    errno=saved;
    return n;
}
