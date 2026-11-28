// FutoXBoard non-commercial research port. See LICENSE.md.
#pragma once
#include "panel.h"
#include <QImage>
#include <sys/mman.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <array>

namespace fxb {
class ShmFrame {
    wl_buffer *buffer_=nullptr;
    void *memory_=MAP_FAILED;
    size_t bytes_=0;
    int width_=0,height_=0;
    bool busy_=false;
    static void release(void *data,wl_buffer*) {static_cast<ShmFrame*>(data)->busy_=false;}
    inline static const wl_buffer_listener listener_{release};
public:
    ShmFrame()=default;
    ShmFrame(const ShmFrame&)=delete;
    ShmFrame& operator=(const ShmFrame&)=delete;
    ~ShmFrame() {
        if(buffer_) wl_buffer_destroy(buffer_);
        if(memory_!=MAP_FAILED) munmap(memory_,bytes_);
    }
    bool init(wl_shm *shm,int width,int height) {
        if(!shm || buffer_ || memory_!=MAP_FAILED || width<160 || width>4096 ||
           height<100 || height>2048) return false;
        const size_t bytes=size_t(width)*size_t(height)*4;
        int fd=memfd_create("fxb-panel",MFD_CLOEXEC | MFD_ALLOW_SEALING);
        if(fd<0) return false;
        if(ftruncate(fd,bytes)<0 ||
           fcntl(fd,F_ADD_SEALS,F_SEAL_SHRINK|F_SEAL_GROW|F_SEAL_SEAL)<0) {
            close(fd);return false;
        }
        void *mem=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
        if(mem==MAP_FAILED) {close(fd);return false;}
        auto *pool=wl_shm_create_pool(shm,fd,int32_t(bytes));
        close(fd);
        if(!pool) {munmap(mem,bytes);return false;}
        auto *buf=wl_shm_pool_create_buffer(pool,0,width,height,width*4,WL_SHM_FORMAT_ARGB8888);
        wl_shm_pool_destroy(pool);
        if(!buf) {munmap(mem,bytes);return false;}
        if(wl_buffer_add_listener(buf,&listener_,this)!=0) {
            wl_buffer_destroy(buf);munmap(mem,bytes);return false;
        }
        buffer_=buf;memory_=mem;bytes_=bytes;width_=width;height_=height;
        return true;
    }
    bool available() const {return buffer_ && !busy_;}
    bool present(Panel &panel,const QImage &frame) {
        if(!available() || !panel.ready() || frame.width()!=width_ ||
           frame.height()!=height_ || frame.format()!=QImage::Format_ARGB32_Premultiplied ||
           frame.bytesPerLine()<width_*4) return false;
        auto *dst=static_cast<unsigned char*>(memory_);
        for(int y=0;y<height_;++y)
            std::memcpy(dst+size_t(y)*width_*4,frame.constScanLine(y),size_t(width_)*4);
        if(!panel.present(buffer_,width_,height_)) return false;
        busy_=true;
        return true;
    }
};
class ShmFrames {
    std::array<ShmFrame,2> slots_;
    bool ready_=false;
public:
    bool init(wl_shm *shm,int width,int height) {
        if(ready_) return false;
        ready_=slots_[0].init(shm,width,height) && slots_[1].init(shm,width,height);
        return ready_;
    }
    bool present(Panel &panel,const QImage &image) {
        if(!ready_) return false;
        for(auto &slot:slots_) if(slot.available()) return slot.present(panel,image);
        return false; // Never overwrite a compositor-owned buffer.
    }
};
}
