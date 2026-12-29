// The projected bank already includes the posed vertices. Select the same
// animation as readPose without also reading a 7 KiB vertex record per frame.
static bool usedProjection;
static int projectedFrame(){
    if(body.death||body.hit>0||body.land>0)
        return 192+(body.death?clamp(int(body.death*12),0,11):
            body.hit>0?12+clamp(int(7-body.hit*13),0,6):19+clamp(int(5-body.land*16.66f),0,4));
    int w=handWeapon(),act=actionFrame(w);
    if(act>=0)return act;
    if(Life::enabled){
        int id=stridePose(w);
        if(id>=0)return 216+id;
    }
    return punch>0?48+clamp(int(16-32*punch),0,15):motion*16+int(phase);
}
static bool cachedBodyPose(bool keep=false,bool reuse=false){
    if(!fastMode||betweenPoses||bodyScale!=1||unsigned(lastPose)>=376||unsigned(outfitId)>=13)return false;
    static bool missing,known;
    static int heldBytes;
    if(missing)return false;
    // Keep repeated samples in the idle vertex buffer. Changing clothes,
    // entering a vehicle or drawing the mesh invalidates lastPose.
    auto storage=keep?reinterpret_cast<uint8_t*>(pose):scratch.tiles;
    int bytes=heldBytes;
    if(!reuse||!bytes){
        auto fp=openData("body.bin");
        if(!fp){missing=true;return false;}
        uint32 h,range[2];
        bool ok=(known||(bulkRead(fp,&h,4,0)&&!memcmp(&h,"VCP1",4)))&&
            bulkRead(fp,range,8,4+4*(outfitId*376+lastPose))&&range[0]>=39*512&&
            range[1]>range[0]&&range[1]-range[0]<=(keep?sizeof pose:sizeof scratch.tiles)&&
            !(range[0]&511)&&!(range[1]&511)&&bulkRead(fp,storage,range[1]-range[0],range[0]);
        fclose(fp);
        if(!ok){missing=true;return false;}
        known=true;
        bytes=range[1]-range[0];
        if(keep)heldBytes=bytes;
    }
    auto dst=playerPixels();
    memset(dst,0,pw*ph*sizeof(Pixel));
    auto data=reinterpret_cast<const uint16*>(storage);
    int end=bytes/2;
    for(int i=0;i+2<=end;){
        int at=data[i++],n=data[i++];
        if(!n)return !at&&i>2;
        if(at+n>pw*ph||i+2*n>end)return false;
        memcpy(dst+at,data+i,4*n);
        i+=2*n;
    }
    return false;
}
static bool paintProjected(){
    int previous=usedProjection?lastPose:-1;
    if(usedProjection){lastPose=-1;usedProjection=false;}
    if(!fastMode||bodyScale!=1)return false;
    int w=handWeapon();
    if(w&&heldModel!=w){
        auto fp=openData("action.bin");uint32 h[4];
        bool ok=bulkRead(fp,h,16,0)&&!memcmp(h,"VCA2",4)&&h[1]==13&&h[2]==16&&h[3]==8192&&
                bulkRead(fp,handMesh(),1024,512+(w-1)*1024);
        if(fp)fclose(fp);
        if(!ok){heldModel=0;return false;}
        heldModel=w;
    }
    betweenPoses=false;
    lastPose=projectedFrame();
    if(cachedBodyPose(true,previous==lastPose)){
        if(w&&lastPose>=216&&previous!=lastPose&&
           !bulkRead(peopleFile,skinFrame.hand,24,34605056+8192*(160*outfitId+lastPose-216))){
            lastPose=-1;return false;
        }
        usedProjection=true;return true;
    }
    lastPose=-1;
    return false;
}
