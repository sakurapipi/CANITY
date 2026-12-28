/* Browser music director: decoded file loops + synthesized per-scene fallback. */
#include "common.h"
#include "music_mood.h"
#include "music.h"
#include "music_route.h"
static MusicWorldInput worldInput={1,1,0};
void MusicSetWorldInput(MusicWorldInput input){worldInput=input;}
static int webDamped,webRoomMuted;
void MusicSetDamped(int inside){webDamped=!!inside;}
void MusicSetRoomAmbienceMuted(int muted){webRoomMuted=!!muted;}
static MusicScene webScene=MUSIC_MENU;
static MusicProviderId webProvider=MUSIC_LOCAL;
static float webMaster=.5f,webGain=0,webDuck=1,webDuckTime=0;
static int webPaused=0,calibrationMusic=0,webMood=MUSIC_MOOD_CLEAN;
static MoodLatch webMoodLatch={-1,-1,0};
static int webPlayScene(int scene){return (int)MusicRouteBacking((MusicScene)scene,calibrationMusic);}
static MusicProvider webCustom[MUSIC_PROVIDER_COUNT];
static void* webContexts[MUSIC_PROVIDER_COUNT];
static char webTracks[MUSIC_SCENE_COUNT][MAX_PATH*3];
static int WebCustomActive(void){return webProvider>=0 && webProvider<MUSIC_PROVIDER_COUNT && webCustom[webProvider].play!=NULL;}
EM_JS(void,js_music_init,(int scene,int builtin),{
    if(Module._musicBus || !Module._actx || !Module._canityAudioUnlocked)return;
    var ctx=Module._actx;
    var backing=ctx.createGain(),gain=ctx.createGain();
    backing.gain.value=1;gain.gain.value=0;backing.connect(gain);var low=ctx.createBiquadFilter();low.type="lowpass";low.Q.value=-3;
    low.frequency.value=ctx.sampleRate*.49;gain.connect(low);low.connect(ctx.destination);
    Module._musicBus={low:low,backing:backing,gain:gain,source:null,buffers:{},loading:{},scene:scene,serial:0,
        builtin:!!builtin,offset:0,paths:{},startedAt:0,paused:false,stem:null,stemBuffers:{},
         stemTier:0,stemOffset:0,stemStartedAt:0,stemMuted:0};
    var bus=Module._musicBus;
    bus.ring=ctx.createOscillator();bus.ring.type='sine';bus.ring.frequency.value=1088;
    bus.ringGain=ctx.createGain();bus.ringGain.gain.value=0;
    bus.ring.connect(bus.ringGain);bus.ringGain.connect(gain);bus.ring.start();
    Module._musicStem=function(tier,offset,skipFade,room,roomMuted){
        var m=Module._musicBus;if(!m)return;
        var now=ctx.currentTime,old=m.stem;m.stem=null;
        if(old){
            old.voice.gain.setTargetAtTime(0,now,.09);
            old.source.onended=function(){old.source.disconnect();old.voice.disconnect();};
            try{old.source.stop(now+(skipFade?0:.50));}catch(e){}
        }
        if(tier<=0 || m.paused || (tier===1 && roomMuted))return;
        /* One extra cache key for crisis without material ambience. */
        var key=roomMuted?21:tier===1?7+room:14+room;
        if(!m.stemBuffers[key]){
            var at=Module._CanityMoodThemeChannel(tier,room,0);
            if(!at)return;
            var sampleRate=22050, count=sampleRate*16;
            var buffer=ctx.createBuffer(2,count,sampleRate);
            buffer.getChannelData(0).set(HEAPF32.subarray(at>>2,(at>>2)+count));
            var right=Module._CanityMoodThemeChannel(tier,room,1);buffer.getChannelData(1).set(HEAPF32.subarray(right>>2,(right>>2)+count));
            if(tier===2)for(var ch=0;ch<2;ch++){
                var bed=Module._CanityMoodThemeChannel(1,room,ch)>>2,dst=buffer.getChannelData(ch);
                for(var i=0;i<count;i++)dst[i]=.84*dst[i]+(roomMuted?0:.68*HEAPF32[bed+i]);
            }
            m.stemBuffers[key]=buffer;
        }
        var source=ctx.createBufferSource(),v=ctx.createGain();
        source.buffer=m.stemBuffers[key];source.loop=true;v.gain.value=0;
        source.connect(v);v.connect(m.gain);
        /* PCM creation can take longer than a WebAudio render quantum.
           Schedule the new source and its unchanged fade on one live clock,
           not the possibly expired timestamp used to retire the old stem. */
        var start=ctx.currentTime+.01;
        v.gain.setValueAtTime(0,start);v.gain.setTargetAtTime(1,start,.09);
        source.start(start,offset%source.buffer.duration);
        m.stem={source:source,voice:v};m.stemStartedAt=start;m.stemOffset=offset;
    };
    Module._musicDecode=function(m,scene){
        var names=['menu','explore','chase','safe','victory','defeat'];
        if(m.buffers[scene])return Promise.resolve(m.buffers[scene]);
        var path=m.paths[scene]||(globalThis.CANITY_MUSIC_TRACKS && globalThis.CANITY_MUSIC_TRACKS[scene])||'music/'+names[scene]+'.mp3';
        if(!m.loading[scene]){
            function decode(url){return fetch(url).then(function(r){if(!r.ok)throw new Error('music unavailable');return r.arrayBuffer();}).then(function(b){return ctx.decodeAudioData(b);});}
            var queued=(m.decodeQueue || Promise.resolve()).catch(function(){}).then(function(){
                return decode(path);
            });
            m.decodeQueue=queued.catch(function(){});
            m.loading[scene]=queued.catch(function(e){
                if(!m.paths[scene] && path.endsWith('.mp3'))return decode('music/'+names[scene]+'.wav');
                throw e;
            }).then(function(buffer){
                /* Active score plus the most recently warmed chart; bounded cache. */
                Object.keys(m.buffers).forEach(function(k){
                    if(Number(k)!==m.scene && Number(k)!==scene)delete m.buffers[k];
                });
                m.buffers[scene]=buffer;m.chartWarm=-1;
                delete m.loading[scene];return buffer;
            }).catch(function(e){delete m.loading[scene];throw e;});
        }
        return m.loading[scene];
    };
    Module._musicPlay=function(scene,offset){
        var m=Module._musicBus;if(!m)return;
        /* Keep the prior voice until a replacement is ready; fade each voice,
           not the shared master bus, so scene changes cannot click. */
        m.scene=scene;m.offset=offset||0;m.serial++;
        var generation=m.serial;
        function start(buffer){
            if(generation!==m.serial || m.paused)return;
            var node=ctx.createBufferSource(),voice=ctx.createGain(),now=ctx.currentTime;
            node.buffer=buffer;node.loop=true;voice.gain.setValueAtTime(0,now);voice.gain.linearRampToValueAtTime(1,now+.04);
            node.connect(voice);voice.connect(m.backing);node.start(0,m.offset%buffer.duration);
            var old=m.source,oldGain=m.sourceGain;
            if(old){
                if(oldGain){oldGain.gain.cancelScheduledValues(now);oldGain.gain.setValueAtTime(oldGain.gain.value,now);oldGain.gain.linearRampToValueAtTime(0,now+.05);}
                old.onended=function(){old.disconnect();if(oldGain)oldGain.disconnect();old.buffer=null;};
                try{old.stop(now+.06);}catch(ended){old.disconnect();if(oldGain)oldGain.disconnect();}
            }
            m.source=node;m.sourceGain=voice;m.startedAt=now;
        }
        function fallback(){
            if(generation!==m.serial)return;
            var frames=ctx.sampleRate*16,buffer=ctx.createBuffer(2,frames,ctx.sampleRate);
            var base=[36,32,39,30,40,28][scene];
            for(var c=0;c<2;c++){
                var data=buffer.getChannelData(c),phase=c*.2;
                for(var i=0;i<frames;i++){
                    var t=i/ctx.sampleRate;
                    var drone=Math.sin(2*Math.PI*Math.round(base*16)*t/16+phase)*.12;
                    drone+=Math.sin(2*Math.PI*Math.round(base*2.1189*16)*t/16)*.025;
                    var beat=scene===2? .5:1.0,age=t%beat;
                    var pulse=Math.sin(2*Math.PI*52*age)*Math.exp(-age*18)*.06;
                    data[i]=drone+pulse;
                }
            }start(buffer);
        }
        if(m.builtin){fallback();return;}
        if(m.buffers[scene]){start(m.buffers[scene]);return;}
        Module._musicDecode(m,scene).then(start).catch(fallback);

    };
    /* A browser can interrupt an already-unlocked context on focus or output
       change; do not rebuild the score or reset its chart clock to resume.
       Gesture listeners are installed once, and only try on eligible states. */
    if(!Module._musicResumeHandler){
        Module._musicResumeHandler=function(){
            var a=Module._actx;
            if(!a || !Module._canityAudioUnlocked || document.hidden)return;
            if(a.state==='suspended'||a.state==='interrupted')a.resume().catch(function(){});
        };
        document.addEventListener('visibilitychange',Module._musicResumeHandler);
        window.addEventListener('focus',Module._musicResumeHandler);
        window.addEventListener('pointerdown',Module._musicResumeHandler);
        window.addEventListener('keydown',Module._musicResumeHandler);
    }
    if(!Module._musicOnlineHandler){
        Module._musicOnlineHandler=true;
        window.addEventListener('online',function(){
            var m=Module._musicBus;
            if(!m || m.builtin || m.paused || m.buffers[m.scene])return;
            var offset=m.offset+(m.source?Math.max(0,Module._actx.currentTime-m.startedAt):0);
            Module._musicPlay(m.scene,offset);
        });
    }
    Module._musicPlay(bus.scene,0);
});
EM_JS(void,js_music_scene,(int scene),{if(Module._musicPlay && Module._musicBus.scene!==scene)Module._musicPlay(scene,0);});
EM_JS(void,js_music_prewarm,(int scene),{
    var m=Module._musicBus;
    if(m && !m.builtin && !m.buffers[scene] && m.chartWarm!==scene){
        m.chartWarm=scene;Module._musicDecode(m,scene).catch(function(){m.chartWarm=-1;});
    }
});
EM_JS(void,js_music_mode,(int builtin),{if(Module._musicBus){Module._musicBus.builtin=!!builtin;Module._musicPlay(Module._musicBus.scene,0);}});
EM_JS(void,js_music_seek,(float seconds),{if(Module._musicBus)Module._musicPlay(Module._musicBus.scene,seconds);});
EM_JS(void,js_music_tick,(float gain,int tier,float backing,int paused,int dry,float ring,int room,int quiet,int roomMuted),{
    var m=Module._musicBus;if(!m)return;var t=Module._actx.currentTime;
    m.low.frequency.setTargetAtTime(quiet?510:Module._actx.sampleRate*.49,t,.06);
    m.gain.gain.setTargetAtTime(quiet?gain*.29:gain,t,.05);
    if(paused && gain<.0002 && !m.paused){
        m.paused=true;
        if(m.source){m.offset=(m.offset+Math.max(0,t-m.startedAt))%m.source.buffer.duration;try{m.source.stop();}catch(e){}m.source.disconnect();m.source=null;if(m.sourceGain){m.sourceGain.disconnect();m.sourceGain=null;}}
        if(m.stem)m.stemOffset=(m.stemOffset+Math.max(0,t-m.stemStartedAt))%m.stem.source.buffer.duration;
        Module._musicStem(0,0,1);
    }else if(!paused && m.paused){
        m.paused=false;Module._musicPlay(m.scene,m.offset);
        if(tier===m.stemTier && tier>0)Module._musicStem(tier,m.stemOffset,0,room,roomMuted);
    }
    if(m.stemTier!==tier || (tier>0 && (m.stemRoom!==room || m.stemMuted!==roomMuted))){
        m.stemTier=tier;m.stemRoom=room;m.stemMuted=roomMuted;m.stemOffset=0;
        Module._musicStem(tier,0,dry,room,roomMuted);
    }
    m.backing.gain.setTargetAtTime(backing,t,dry?.004:.09);
    m.ringGain.gain.setTargetAtTime(dry||paused?0:ring*.012,t,.3);
});

EM_JS(void,js_music_stop,(void),{var m=Module._musicBus;if(m){
    m.ring.stop();m.ring.disconnect();m.ringGain.disconnect();
    m.serial++;if(m.source){try{m.source.stop();}catch(e){}m.source.disconnect();}
    if(m.sourceGain)m.sourceGain.disconnect();
    Module._musicStem(0,0,1); m.backing.disconnect();m.gain.disconnect();m.low.disconnect();Module._musicBus=null;
}});
void MusicInit(void){js_music_init(webPlayScene(webScene),webProvider==MUSIC_BUILTIN);}
void MusicLoadGameTracks(void){const char* mode=getenv("CANITY_MUSIC");MusicUseProvider(mode && !strcmp(mode,"builtin")?MUSIC_BUILTIN:MUSIC_LOCAL);}
void MusicShutdown(void){if(WebCustomActive())webCustom[webProvider].stop(webContexts[webProvider]);js_music_stop();}
int MusicRegisterProvider(MusicProviderId id,const MusicProvider* api,void* context){if(id<0 || id>=MUSIC_PROVIDER_COUNT || !api || api->version!=1 || !api->play || !api->stop)return 0;webCustom[id]=*api;webContexts[id]=context;return 1;}
int MusicUseProvider(MusicProviderId id){
    if(id<0 || id>=MUSIC_PROVIDER_COUNT || (id!=MUSIC_LOCAL && id!=MUSIC_BUILTIN && !webCustom[id].play))return 0;
    if(WebCustomActive())webCustom[webProvider].stop(webContexts[webProvider]);
    webProvider=id;
    if(WebCustomActive()){
        js_music_tick(0,0,1,1,1,0,0,0,0);
        MusicProvider* p=&webCustom[id];
        if(!p->play(webContexts[id],webTracks[webScene],1)){webProvider=MUSIC_BUILTIN;js_music_mode(1);return 0;}
        if(p->scene)p->scene(webContexts[id],webScene);
        return 1;
    }
    js_music_mode(id==MUSIC_BUILTIN);return 1;
}
EM_JS(int,js_music_track,(int scene,const char* path),{var m=Module._musicBus;if(!m)return 0;m.paths[scene]=UTF8ToString(path);delete m.buffers[scene];delete m.loading[scene];if(m.scene===scene)Module._musicPlay(scene,0);return 1;});
int MusicSetTrack(MusicScene scene,const char* path){if(scene<0 || scene>=MUSIC_SCENE_COUNT || !path || !path[0] || strlen(path)>=sizeof(webTracks[0]))return 0;strcpy(webTracks[scene],path);if(WebCustomActive() && scene==webScene)return webCustom[webProvider].play(webContexts[webProvider],path,1);return js_music_track(scene,path);}
void MusicSetScene(MusicScene scene){if(scene<0 || scene>=MUSIC_SCENE_COUNT || scene==webScene || calibrationMusic)return;webScene=scene;if(WebCustomActive()){MusicProvider* p=&webCustom[webProvider];p->play(webContexts[webProvider],webTracks[scene],1);if(p->scene)p->scene(webContexts[webProvider],scene);}else {js_music_scene(webPlayScene(scene));if(webPlayScene(scene)!=(int)scene)js_music_prewarm(scene);}}
void MusicSetMasterVolume(float volume){webMaster=isfinite(volume)?fmaxf(0,fminf(1,volume)):0;}
void MusicSetPaused(int paused){webPaused=!!paused;if(!paused && WebCustomActive() && webCustom[webProvider].pause)webCustom[webProvider].pause(webContexts[webProvider],0);}
void MusicDuck(float seconds,float gain){if(seconds<=0)return;if(webDuckTime<=0 || gain<webDuck)webDuck=fmaxf(0,gain);if(seconds>webDuckTime)webDuckTime=seconds;}
void MusicNotify(MusicEvent event){MusicDuck(event==MUSIC_EVENT_GATE?2:1.5f,event==MUSIC_EVENT_CAUGHT?.15f:.35f);}
void MusicTick(float dt){
    if(!(dt>=0))return;
    js_music_init(webPlayScene(webScene),webProvider==MUSIC_BUILTIN);
    webDuckTime=fmaxf(0,webDuckTime-dt);if(webDuckTime<=0)webDuck=1;
    float target=webPaused?0:webMaster*(calibrationMusic?1:webDuck);
    /* Reach mute exactly in bounded time, including the background tab. */
    float step=fminf(dt,1)*4;
    webGain=webGain<target?fminf(target,webGain+step):fmaxf(target,webGain-step);
    MusicMixPlan plan=MusicRouteMix(worldInput,&webMoodLatch,webScene,!WebCustomActive(),calibrationMusic,webPaused,dt);
    webMood=plan.tier;
    if(WebCustomActive()){
        MusicProvider* p=&webCustom[webProvider];
        if(p->gain)p->gain(webContexts[webProvider],webGain);
        if(p->tick)p->tick(webContexts[webProvider],dt);
        if(webPaused && webGain==0 && p->pause)p->pause(webContexts[webProvider],1);
    }else js_music_tick(webGain,webMood,plan.backing,webPaused,plan.dry,plan.ring,plan.room,webDamped,webRoomMuted);
}
void MusicSeekSeconds(float seconds){if(seconds>=0 && !WebCustomActive())js_music_seek(seconds);}
float MusicEffectiveGain(void){return webGain;}
MusicScene MusicCurrentScene(void){return webScene;}
MusicProviderId MusicCurrentProvider(void){return webProvider;}
const char* MusicLastError(void){return "";}

EM_JS(int,js_music_calibratable,(int scene),{var m=Module._musicBus;return m && !m.builtin && m.buffers[scene]?1:0;});
int MusicCanCalibrate(void){return !WebCustomActive() && js_music_calibratable(webScene);}
EM_JS(void,js_music_unlock,(void),{
    if(Module._actx && Module._actx.state==='suspended')Module._actx.resume().catch(function(){});
});
int MusicPrepareForCalibration(void){
    js_music_init(webPlayScene(webScene),webProvider==MUSIC_BUILTIN);js_music_unlock();
    if(!MusicCanCalibrate()){js_music_prewarm(webScene);return 0;}
    js_music_scene(webScene);calibrationMusic=1;webPaused=0;webDuck=1;webDuckTime=0;
    js_music_tick(webMaster,0,1,0,1,0,0,0,0);return 1;
}
void MusicEndCalibration(void){if(calibrationMusic){calibrationMusic=0;js_music_scene(webPlayScene(webScene));}}
