// Preproject the supplied meshes with the PC renderer. Runs retain both the
// original 128x128 texture samples and exact 16-bit pixel depths for occlusion.
#include "../main/game.cpp"
int main(int argc,char** argv){
    if(argc!=2)return 1;
    tick(0,0);
    for(int wait=0;script.waiting&&wait<12;wait++)tick(0,.05f);
    if(!ready||!Life::enabled||!roadCount)return 2;
    auto action=openData("action.bin");
    auto out=fopen(argv[1],"wb");
    if(!out||!action)return 3;
    constexpr int entries=376*13;
    uint32 offsets[entries+1]={};
    uint8_t zeros[512]={};
    for(int i=0;i<39;i++)fwrite(zeros,1,512,out);
    int peak=0;
    for(int k=0;k<13;k++){
        if(!outfit(k))return 4;
        for(int p=0;p<376;p++){
            bool ok=p<64?bulkRead(poseFile,pose,vertices*6,poseOffset+p*vertices*6):
                p<192?bulkRead(action,pose,vertices*6,33280+(k*128+p-64)*8192):
                p<216?packRead(pose,vertices*6,88064+(k*24+p-192)*8192):
                bulkRead(peopleFile,&skinFrame,24+vertices*6,34605056+8192*(160*k+p-216));
            if(!ok)return 5;
            body.death=p>=192&&p<204;
            rasterBody();
            auto a=playerPixels();
            long start=ftell(out);
            offsets[k*376+p]=start;
            for(int i=0;i<pw*ph;){
                if(!a[i].depth){i++;continue;}
                int begin=i;
                while(i<pw*ph&&a[i].depth)i++;
                uint16 h[]={uint16(begin),uint16(i-begin)};
                fwrite(h,1,4,out);fwrite(a+begin,4,i-begin,out);
            }
            fwrite(zeros,1,4,out);
            int n=ftell(out)-start;
            if(n<=4||n>16384)return 6;
            peak=max(peak,n);
            fwrite(zeros,1,(-n)&511,out);
        }
    }
    offsets[entries]=ftell(out);
    if(fseek(out,0,SEEK_SET)||fwrite("VCP1",1,4,out)!=4||
       fwrite(offsets,4,entries+1,out)!=entries+1||fclose(out))return 7;
    printf("%d frames, peak %d bytes, file %u bytes\n",entries,peak,offsets[entries]);
}
