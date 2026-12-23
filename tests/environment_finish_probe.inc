/* Inspect a single actual production wall at eye height. Unlike the gameplay
 * captures, lighting/camera are locked and no actors can mask the material.
 * A non-emissive skin must never reveal a lamp inside the solid neighbouring
 * cell. A genuine opening (no wall) is the positive control. */
static int inspectScars(int cpu){
    focus(15.42f,16.50f,1,0);
    camera3=(VolView){.eye={posX,posY,.75f,7},.lens={1,0,1,0},
                      .tone={1.27f,1.27f*renderW/renderH,1,1},.haze={.036f,.045f,.055f,.048f}};
    unsigned g=gridHash(),cells=cellHash();V3 a=v3(17,16,0),b=v3(17,17,0);
    for(int family=0;family<7;family++){
        GenerateThemeTextures(family);
        unsigned oldHash=0,oldMesh=0;
        for(int frame=0;frame<(family==6?12:2);frame++){
            g_timeSec=7+.32*frame;sceneActive=1;sceneFailed=0;vertCount=0;
            unsigned seed=0xe4ac1d9cu;seed=(seed/100u)*100u+93u;
            wallFinish3(a,b,1.46f,3*family,seed);
            CHECK(!sceneFailed&&vertCount>=6&&vertCount<=180);
            unsigned mesh=sum32(verts,(size_t)vertCount*sizeof *verts);
            for(int i=0;i<vertCount;i++){
                V3 p=verts[i].p;CHECK(p.x>16.982f&&p.x<17.14f&&p.y>=15.9999f&&p.y<=17.0001f&&p.z>=-.0001f&&p.z<=1.4601f);
            }
            CHECK(directFrame(cpu));unsigned hash=sum32(pixels,(size_t)renderW*renderH*sizeof(*pixels));
            if(!frame || family==6){
                char file[90];snprintf(file,sizeof file,"finish-%d-%02d-%s.pnm",family,frame,cpu?"cpu":"gpu");
                capture(file);
            }
            if(frame && family<6){CHECK(mesh==oldMesh);CHECK(hash==oldHash);}
#ifdef CANITY_NARRATIVE_WALLS4
            if(frame && family==6){CHECK(mesh!=oldMesh);CHECK(hash!=oldHash);}
#endif
            oldHash=hash;oldMesh=mesh;
            int wallVertices=vertCount;
            slab3(v3(17.36f,16.5f,.72f),.04f,.13f,.15f,0xffffa0,VOL_LAMP);
            CHECK(directFrame(cpu));CHECK(sum32(pixels,(size_t)renderW*renderH*sizeof(*pixels))==hash);
            memmove(verts,verts+wallVertices,(size_t)(vertCount-wallVertices)*sizeof *verts);
            vertCount-=wallVertices;CHECK(directFrame(cpu));
            unsigned lamp=sum32(pixels,(size_t)renderW*renderH*sizeof(*pixels));CHECK(lamp!=hash);
            for(int j=0;j<vertCount;j++)verts[j].rgb=0x311f21;
            CHECK(directFrame(cpu));CHECK(sum32(pixels,(size_t)renderW*renderH*sizeof(*pixels))!=lamp);
        }
    }
    g_timeSec=7;CHECK(gridHash()==g&&cellHash()==cells);
    puts("PASS sealed walls, moving membrane probe, CPU/D3D closeups");return 0;
}

