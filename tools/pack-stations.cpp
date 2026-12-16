// Windows Compression API. Each geographic tile can be unpacked independently.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <compressapi.h>
#include <fstream>
#include <string>
#include <vector>
int main(int argc,char** argv){
    if(argc!=3)return 1;
    std::ifstream in(argv[1]);
    std::ofstream out(argv[2],std::ios::binary);
    COMPRESSOR_HANDLE h{};
    if(!in || !out || !CreateCompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&h))return 2;
    std::string line,block,key;
    auto finish=[&]{
        if(block.empty())return;
        size_t size=0;
        Compress(h,block.data(),block.size(),nullptr,0,&size);
        std::vector<char> bytes(size);
        if(!size || !Compress(h,block.data(),block.size(),bytes.data(),size,&size))exit(3);
        unsigned n=unsigned(size),m=unsigned(block.size());
        int a,b;
        if(sscanf(key.c_str(),"#%*c:%d:%d",&a,&b)!=2)exit(4);
        out.put(key[1]);out.put(a+90);out.put(b+90);
        out.write((const char*)&n,4);out.write((const char*)&m,4);out.write(bytes.data(),size);
        block.clear();
    };
    while(std::getline(in,line)){
        if(line[0]=='#'){finish();key=line;}
        else block+=line+'\n';
    }
    finish();CloseCompressor(h);return out?0:5;
}
