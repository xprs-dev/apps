#include <ctype.h>
#define _GNU_SOURCE
/*
 * A native HAL for the chat wapp's tests: hal_db_* on zx, the host's own
 * database engine (sdk/hal_db_zx.c, linked by run.sh), an in-memory KV, a capture of everything hal_msg_send says, and an
 * injectable event queue for module_handle_event. Modelled on
 * circles/tests/native/hal_mock.c.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include "../../../sdk/wapp_xprs.h"

const char *g_root = "/tmp/chat_native_test";

/* ---- multi-node simulator hooks (NULL = default single-node behaviour, so
 *      test_room.c is untouched; sim.c installs these to network N nodes) ---- */
const char* (*g_hk_identity)(void) = 0;
int32_t (*g_hk_send)(const char*,uint32_t,char*,uint32_t) = 0;
int32_t (*g_hk_message)(const char*,uint32_t,const char*,uint32_t,uint32_t,char*,uint32_t) = 0;
int32_t (*g_hk_broadcast)(const char*,uint32_t,const char*,uint32_t,const char*,uint32_t,char*,uint32_t) = 0;
int32_t (*g_hk_read)(const char*,uint32_t) = 0;
int32_t (*g_hk_groups)(char*,uint32_t) = 0;
int32_t (*g_hk_roster)(const char*,uint32_t,char*,uint32_t) = 0;
int32_t (*g_hk_unlock)(const char*,uint32_t,const char*,uint32_t) = 0;
int32_t (*g_hk_redact)(const char*,uint32_t,const char*,uint32_t,const char*,uint32_t) = 0;
int32_t (*g_hk_folder)(const char*,uint32_t,const char*,uint32_t,char*,uint32_t) = 0;
int32_t (*g_hk_picture)(const char*,uint32_t,const char*,uint32_t) = 0;
int32_t (*g_hk_invite)(const char*,uint32_t,const char*,uint32_t) = 0;
int32_t (*g_hk_accept)(const char*,uint32_t) = 0;
void hal_db_zx_root(const char *root);
void hal_db_zx_query_cap(uint32_t cap);
/* A node's data directory: where its stores open from now on. */
void mock_set_root(const char* r){ static char b[256]; snprintf(b,sizeof(b),"%s",r); g_root=b; hal_db_zx_root(b); }

/* ---- capture of hal_msg_send ---- */
#define MAXCAP 8000
static char* g_cap[MAXCAP]; static int g_capn=0;
void cap_clear(void){ for(int i=0;i<g_capn;i++) free(g_cap[i]); g_capn=0; }
int  cap_count(const char* s){ int n=0; for(int i=0;i<g_capn;i++) if(strstr(g_cap[i],s)) n++; return n; }
int  cap_contains(const char* s){ return cap_count(s)>0; }
const char* cap_find(const char* s){ for(int i=0;i<g_capn;i++) if(strstr(g_cap[i],s)) return g_cap[i]; return 0; }
const char* cap_nth(int i){ return i<g_capn? g_cap[i]:0; }
int  cap_n(void){ return g_capn; }
void hal_msg_send(const char* json, uint32_t len){
  if(g_capn<MAXCAP){ char* c=(char*)malloc(len+1); memcpy(c,json,len); c[len]=0; g_cap[g_capn++]=c; }
}

/* ---- injectable host inbox ---- */
static char g_inbox[16384]; static int g_inbox_set=0;
void inbox_set(const char* s){ strncpy(g_inbox,s,sizeof(g_inbox)-1); g_inbox[sizeof(g_inbox)-1]=0; g_inbox_set=1; }
uint32_t hal_msg_available(void){ return g_inbox_set? (uint32_t)strlen(g_inbox):0; }
uint32_t hal_msg_recv(char* buf, uint32_t cap){ if(!g_inbox_set) return 0; uint32_t n=strlen(g_inbox); if(n>cap)n=cap; memcpy(buf,g_inbox,n); g_inbox_set=0; return n; }

/* ---- injectable core event queue ---- */
#define EVQ 64
static char* g_ev_topic[EVQ]; static char* g_ev_row[EVQ]; static int g_ev_r=0, g_ev_w=0;
/* ---- the core's codec, for the fixtures ----
 * A fixture may write a packet the old ways: "wire":"t:message f:.. m:words"
 * (an archive row) or "fields":[["t","message"],...] (a delivery). The host
 * hands a wapp neither any more, only "packet", the core's parse in its JSON
 * form (XPRS.md 4.10). Every row the tests feed in is turned into that shape
 * here, as the host's _packetRows and WappDelivery do. */
static unsigned put_esc(char* o,unsigned n,unsigned cap,const char* s,unsigned l){
  for(unsigned i=0;i<l&&n+3<cap;i++){ if(s[i]=='"'||s[i]=='\\') o[n++]='\\'; o[n++]=s[i]; }
  return n;
}
/* The JSON form of a spec-written packet [w] (m: runs to the end). */
void mock_packet(const char* w,char* o,unsigned cap){
  unsigned n=0; o[n++]='{'; int first=1;
  while(*w&&n+8<cap){
    while(*w==' ') w++;
    const char* k=w; while(*w&&*w!=':'&&*w!=' ') w++;
    if(*w!=':'){ while(*w&&*w!=' ') w++; continue; }
    unsigned kl=(unsigned)(w-k); w++;
    const char* v=w; int m=kl==1&&k[0]=='m';
    while(*w&&(m||*w!=' ')) w++;
    if(!first){ o[n++]=','; } first=0;
    o[n++]='"'; n=put_esc(o,n,cap,k,kl); o[n++]='"'; o[n++]=':'; o[n++]='"';
    n=put_esc(o,n,cap,v,(unsigned)(w-v)); o[n++]='"';
  }
  o[n++]='}'; o[n]=0;
}
/* A JSON string at p (after its quote) decoded into o; returns past it. */
static const char* jstr_at(const char* p,char* o,unsigned cap){
  unsigned n=0;
  while(*p&&*p!='"'){ if(*p=='\\'&&p[1]){ p++; if(*p=='n'){ if(n+1<cap) o[n++]='\n'; p++; continue; } } if(n+1<cap) o[n++]=*p; p++; }
  o[n]=0; return *p?p+1:p;
}
/* [in] with every "wire":"..." and "fields":[[..]] turned into "packet":{..}. */
static char* core_rows(const char* in){
  size_t cap=strlen(in)*2+4096; char* out=malloc(cap); size_t n=0;
  static char val[8192], pk[16384];
  while(*in&&n+1<cap){
    if(!strncmp(in,"\"wire\":\"",8)){
      in=jstr_at(in+8,val,sizeof val);
      mock_packet(val,pk,sizeof pk);
      n+=snprintf(out+n,cap-n,"\"packet\":%s",pk); continue;
    }
    if(!strncmp(in,"\"fields\":[",10)){
      in+=10; pk[0]=0;
      while(*in==' '||*in==',') in++;
      while(*in=='['){
        in++; static char k[64]; in=jstr_at(in+1,k,sizeof k); in++; in=jstr_at(in+1,val,sizeof val);
        while(*in&&*in!=']'){ in++; } if(*in) in++;
        while(*in==' '||*in==',') in++;
        pkt_put(pk,sizeof pk,k,val);
      }
      if(*in==']') in++;
      if(!pkt_end(pk,sizeof pk)) strcpy(pk,"{}");
      n+=snprintf(out+n,cap-n,"\"packet\":%s",pk); continue;
    }
    out[n++]=*in++;
  }
  out[n]=0; return out;
}
void event_push(const char* topic, const char* row){
  if(g_ev_w-g_ev_r>=EVQ) return;
  g_ev_topic[g_ev_w%EVQ]=strdup(topic); g_ev_row[g_ev_w%EVQ]=core_rows(row); g_ev_w++;
}
/* No lang/ files in the harness: every wtr() falls back to its English literal,
 * which is also what the tests compare against. */
uint32_t hal_i18n_get(const char* k,uint32_t kl,char* o,uint32_t oc){ (void)k;(void)kl;(void)o;(void)oc; return 0; }
int32_t hal_event_subscribe(const char* t,uint32_t l){ (void)t;(void)l; return 0; }
int32_t hal_event_unsubscribe(const char* t,uint32_t l){ (void)t;(void)l; return 0; }
int32_t hal_event_publish(const char* t,uint32_t tl,const char* p,uint32_t pl){ (void)t;(void)tl;(void)p;(void)pl; return 0; }
uint32_t hal_event_available(void){ return (uint32_t)(g_ev_w-g_ev_r); }
uint32_t hal_event_recv(char* tb,uint32_t tc,char* rb,uint32_t rc){
  if(g_ev_w==g_ev_r) return 0;
  int i=g_ev_r%EVQ; g_ev_r++;
  snprintf(tb,tc,"%s",g_ev_topic[i]); uint32_t n=strlen(g_ev_row[i]); if(n>rc) n=rc; memcpy(rb,g_ev_row[i],n);
  free(g_ev_topic[i]); free(g_ev_row[i]); return n;
}

/* ---- log capture ---- */
static char* g_log[2000]; static int g_logn=0;
void hal_log(int32_t lvl,const char* m,uint32_t n){ (void)lvl; if(g_logn<2000){ char* c=malloc(n+1); memcpy(c,m,n); c[n]=0; g_log[g_logn++]=c; } }
int log_count(const char* s){ int k=0; for(int i=0;i<g_logn;i++) if(strstr(g_log[i],s)) k++; return k; }
void log_clear(void){ for(int i=0;i<g_logn;i++) free(g_log[i]); g_logn=0; }

/* ---- time / identity ---- */
static uint64_t g_now=1700000000ULL;
void mock_set_time(uint64_t t){ g_now=t; }
uint64_t hal_time_ms(void){ return g_now*1000; }
uint64_t hal_time_epoch(void){ return g_now; }
int32_t hal_time_utc_offset(void){ return 0; }
uint32_t hal_identity(char* b,uint32_t cap){ const char* s= g_hk_identity? g_hk_identity() : "X1TEST"; uint32_t n=strlen(s); if(n>cap)n=cap; memcpy(b,s,n); return n; }

/* ---- kv (in memory) ---- */
#define KVMAX 256
static char* g_kv_k[KVMAX]; static char* g_kv_v[KVMAX]; static uint32_t g_kv_l[KVMAX]; static int g_kv_ns_of[KVMAX]; static int g_kvn=0;
static int g_kv_ns=0;   /* the active node's KV namespace; sim.c sets it on load */
void mock_kv_ns(int n){ g_kv_ns=n; }
static int kv_find(const char* k,uint32_t kl){ for(int i=0;i<g_kvn;i++) if(g_kv_ns_of[i]==g_kv_ns&&strlen(g_kv_k[i])==kl&&!memcmp(g_kv_k[i],k,kl)) return i; return -1; }
void mock_kv_set(const char* k,const char* v){ int i=kv_find(k,strlen(k)); if(i<0){ i=g_kvn++; g_kv_k[i]=strdup(k); g_kv_v[i]=0; g_kv_ns_of[i]=g_kv_ns; } free(g_kv_v[i]); g_kv_v[i]=strdup(v); g_kv_l[i]=strlen(v); }
int mock_kv_exists(const char* k){ return kv_find(k,strlen(k))>=0; }
uint32_t hal_kv_get(const char* k,uint32_t kl,char* o,uint32_t cap){ int i=kv_find(k,kl); if(i<0) return 0; uint32_t n=g_kv_l[i]; if(n>cap)n=cap; memcpy(o,g_kv_v[i],n); return n; }
int32_t hal_kv_set(const char* k,uint32_t kl,const char* v,uint32_t vl){ char kk[64]; if(kl>=sizeof(kk)) return -1; memcpy(kk,k,kl); kk[kl]=0; int i=kv_find(kk,kl); if(i<0){ i=g_kvn++; g_kv_k[i]=strdup(kk); g_kv_v[i]=0; g_kv_ns_of[i]=g_kv_ns; } free(g_kv_v[i]); g_kv_v[i]=malloc(vl+1); memcpy(g_kv_v[i],v,vl); g_kv_v[i][vl]=0; g_kv_l[i]=vl; return 0; }
int32_t hal_kv_delete(const char* k,uint32_t kl){ int i=kv_find(k,kl); if(i<0) return -1; free(g_kv_k[i]); free(g_kv_v[i]); for(int j=i;j<g_kvn-1;j++){ g_kv_k[j]=g_kv_k[j+1]; g_kv_v[j]=g_kv_v[j+1]; g_kv_l[j]=g_kv_l[j+1]; g_kv_ns_of[j]=g_kv_ns_of[j+1]; } g_kvn--; return 0; }

/* ---- xprs doors ---- */
static int g_bcast_n=0; static char g_last_wire[1024]; static char g_history[65536]="[]";
const char* mock_last_wire(void){ return g_last_wire; }
static int g_ui_attached=1;
void mock_ui_attached(int on){ g_ui_attached=on; }
int32_t hal_ui_attached(void){ return g_ui_attached; }
void mock_clear_wire(void){ g_last_wire[0]=0; }
void mock_set_history(const char* json){ char* c=core_rows(json); snprintf(g_history,sizeof(g_history),"%s",c); free(c); }
/* The core's answer to a send: 0 aired, -2 "not a member of that group". */
static int32_t g_send_rc = 0;
void mock_set_send_rc(int32_t rc){ g_send_rc = rc; }
/* The packet door: the JSON form only (a wire is refused, as the host does),
 * kept in g_last_wire as what the core was asked to air; the section 5 id it
 * hands back is the mock's own. */
static int g_send_seq=0;
int32_t hal_xprs_send(const char* j,uint32_t l,char* id,uint32_t cap){ if(g_hk_send) return g_hk_send(j,l,id,cap); if(g_send_rc) return g_send_rc; if(!l||j[0]!='{') return -1; if(l>=sizeof(g_last_wire)) return -1; memcpy(g_last_wire,j,l); g_last_wire[l]=0; if(id&&cap>=7) snprintf(id,cap,"s%05d",++g_send_seq); return 0; }
/* A note of what the core was asked to send, in the JSON form. */
static void note_packet(const char* t,const char* d,const char* edit,const char* m){
  g_last_wire[0]=0;
  pkt_put(g_last_wire,sizeof g_last_wire,"t",t); pkt_put(g_last_wire,sizeof g_last_wire,"f","X1SELF");
  pkt_put(g_last_wire,sizeof g_last_wire,"d",d); pkt_put(g_last_wire,sizeof g_last_wire,"edit",edit);
  pkt_put(g_last_wire,sizeof g_last_wire,"x","sealed"); pkt_put(g_last_wire,sizeof g_last_wire,"m",m);
  pkt_end(g_last_wire,sizeof g_last_wire);
}
int32_t hal_xprs_unlock(const char* id,uint32_t il,const char* pass,uint32_t pl){ if(g_hk_unlock) return g_hk_unlock(id,il,pass,pl); return 0; }
int32_t hal_xprs_redact(const char* c,uint32_t cl,const char* t,uint32_t tl,const char* p,uint32_t pl){ if(g_hk_redact) return g_hk_redact(c,cl,t,tl,p,pl); return 0; }
/* hal_xprs_kind: the core's xprsAddressKind, mirrored (a stand-in core,
 * docs/architecture.md 6). Only the station/open distinction and the
 * foreign form matter to the wapp. */
static int mock_is_foreign(const char* to,uint32_t tl);
int32_t hal_xprs_kind(const char* a,uint32_t l,char* o,uint32_t cap){
  if(!l) return 0;
  const char* k;
  int dash=0, digit=0; for(uint32_t i=0;i<l;i++) if(a[i]=='-') dash=1;
  for(uint32_t i=1;i<l && i<3;i++) if(a[i]>='0'&&a[i]<='9') digit=1;
  /* TG<5-12 digits>[G|H]: a Telegram chat (core xprsNetworkOf). */
  int tg = l>=7 && a[0]=='T' && a[1]=='G';
  if(tg){ uint32_t d=2; while(d<l && a[d]>='0'&&a[d]<='9') d++;
    /* and a topic of a supergroup: TG<id>H<topic> */
    uint32_t e=d+1; if(d<l && a[d]=='H') while(e<l && a[e]>='0'&&a[e]<='9') e++;
    tg = d-2>=5 && d-2<=12 && (d==l || (d==l-1 && (a[d]=='G'||a[d]=='H')) || (a[d]=='H' && e==l)); }
  if(tg) k = "foreign:telegram";
  else if(mock_is_foreign(a,l)) k = a[1]=='T' ? "foreign:meshtastic" : "foreign:meshcore";
  else if((l>=6 && a[0]=='X' && a[1]>='1' && a[1]<='5') || dash || digit)
    k = (a[0]=='X'&&a[1]=='5') ? "closed" : (a[0]=='X'&&a[1]=='1') ? "user" : (a[0]=='X'&&a[1]=='4') ? "device" : (a[0]=='X'&&a[1]=='2') ? "bot" : "station";
  else k="open";
  uint32_t n=strlen(k); if(n>cap) return -(int32_t)n; memcpy(o,k,n); return (int32_t)n;
}
/* The core's verdict for a node of another network (XPRS.md 3.2, MT/MC and
 * eight hex): never sealed (-3), plain through a gateway (3). */
static int mock_is_foreign(const char* to,uint32_t tl){ if(tl!=10||to[0]!='M'||(to[1]!='T'&&to[1]!='C')) return 0; for(uint32_t i=2;i<tl;i++){ char c=to[i]; if(!((c>='0'&&c<='9')||(c>='A'&&c<='F'))) return 0; } return 1; }
/* A closed group's post goes through here now (sealed by the core): what the
 * core was ASKED to send is kept (JSON form) in g_last_wire, and the
 * core's "not a member" (mock_set_send_rc(-2)) is answered for a group. */
void mock_og_note(const char* to,uint32_t tl);
int32_t hal_xprs_message(const char* to,uint32_t tl,const char* t,uint32_t l,uint32_t priv,char* id,uint32_t cap){ if(g_hk_message) return g_hk_message(to,tl,t,l,priv,id,cap); if(tl>=2&&to[0]=='X'&&to[1]=='1'&&l>20&&strstr(t,"moderator")) mock_og_note(to,tl); int grp=tl>=2&&to[0]=='X'&&to[1]=='5'; if(grp&&g_send_rc){ if(g_send_rc==4&&id&&cap>=7) snprintf(id,cap,"h%05d",++g_bcast_n); return g_send_rc; } if(grp){ char d[64],m[1200]; snprintf(d,sizeof d,"%.*s",(int)tl,to); snprintf(m,sizeof m,"%.*s",(int)l,t); note_packet("message",d,"",m); } int fx=mock_is_foreign(to,tl); if(fx&&priv) return -3; snprintf(id,cap,"m%05d",++g_bcast_n); return fx?3:(priv?1:2); }
static char g_bcast_scope[16];
/* The scope the wapp asked for on the last broadcast. 13.11 makes this the
 * only difference between the two broadcast rooms, so a test has to see it. */
const char* mock_bcast_scope(void){ return g_bcast_scope; }
void mock_bcast_scope_clear(void){ g_bcast_scope[0]=0; }
int32_t hal_xprs_broadcast(const char* t,uint32_t l,const char* s,uint32_t sl,const char* r,uint32_t rl,char* id,uint32_t cap){ if(g_hk_broadcast) return g_hk_broadcast(t,l,s,sl,r,rl,id,cap); (void)t;(void)l;(void)r;(void)rl; { uint32_t n=sl<sizeof(g_bcast_scope)-1?sl:sizeof(g_bcast_scope)-1; memcpy(g_bcast_scope,s,n); g_bcast_scope[n]=0; } snprintf(id,cap,"b%05d",++g_bcast_n); return 2; }
/* hal_xprs_post: a stand-in for the core's XprsSend.post, the one door the
 * wapp says anything through. It composes what the core composes and hands
 * it to the doors above (and through them to sim.c's hooks), so a test reads
 * the packet that would have gone and the sim carries it. mock_post_r() is
 * the reply target of the post in flight, for the hooks that deliver it. */
void xprs_stamp(char *out, unsigned max, unsigned long long epoch);
void xprs_id(const char *wire, unsigned len, char out[7]);
int32_t hal_xprs_edit(const char* to,uint32_t tl,const char* orig,uint32_t ol,const char* t,uint32_t l,uint32_t priv,char* id,uint32_t cap);
int32_t hal_xprs_withdraw(const char* to,uint32_t tl,const char* orig,uint32_t ol);
static char g_post_r[72]; static char g_last_post[2400];
const char* mock_post_r(void){ return g_post_r; }
const char* mock_last_post(void){ return g_last_post; }
/* The string (or bare number/bool) value of "k" in a flat JSON object. */
static int pj(const char* j,const char* k,char* o,size_t cap){
  char key[24]; snprintf(key,sizeof key,"\"%s\":",k); o[0]=0;
  const char* p=strstr(j,key); if(!p) return 0; p+=strlen(key);
  size_t n=0;
  if(*p=='"'){ p+=1; while(*p&&*p!='"'&&n<cap-1){ if(*p=='\\'&&p[1]){ p+=1; o[n]= *p=='n'?'\n':*p; n+=1; p+=1; continue; } o[n]=*p; n+=1; p+=1; } }
  else while(*p&&*p!=','&&*p!='}'&&n<cap-1){ o[n]=*p; n+=1; p+=1; }
  o[n]=0; return 1;
}
static int mock_open_name(const char* a){ char k[24]; int32_t n=hal_xprs_kind(a,strlen(a),k,sizeof k); return n==4&&!memcmp(k,"open",4); }
static void upper_in_place(char* c){ for(;*c;c+=1) *c=(char)toupper((unsigned char)*c); }
static int32_t g_post_rc; void mock_set_post_rc(int32_t rc){ g_post_rc=rc; }
int32_t hal_xprs_post(const char* j,uint32_t jl,char* id,uint32_t cap){
  if(g_post_rc) return g_post_rc;  /* the core refuses */
  char js[2400]; snprintf(js,sizeof js,"%.*s",(int)jl,j); snprintf(g_last_post,sizeof g_last_post,"%s",js);
  static char text[1000]; char to[24],sc[16],r[72],react[8],ed[16],wd[16],pass[80],want[8],hide[8];
  pj(js,"to",to,sizeof to); pj(js,"scope",sc,sizeof sc); pj(js,"text",text,sizeof text);
  pj(js,"r",r,sizeof r); pj(js,"react",react,sizeof react); pj(js,"edit",ed,sizeof ed);
  pj(js,"withdraw",wd,sizeof wd); pj(js,"pass",pass,sizeof pass); pj(js,"want",want,sizeof want);
  pj(js,"hide",hide,sizeof hide);
  unsigned w=(unsigned)atoi(want);
  upper_in_place(to);
  snprintf(g_post_r,sizeof g_post_r,"%s",r);
  int32_t rc;
  if(!strcmp(hide,"true")){
    char convo[32]; char up[16]; snprintf(up,sizeof up,"%s",sc[0]?sc:"local"); upper_in_place(up);
    if(to[0]) snprintf(convo,sizeof convo,"%s%s",(to[0]=='X'&&to[1]=='5')||mock_open_name(to)?"#":"",to);
    else snprintf(convo,sizeof convo,"#%s",up);
    hal_xprs_redact(convo,strlen(convo),text,strlen(text),pass,strlen(pass));
    g_post_r[0]=0; return 2;
  }
  int closed=to[0]=='X'&&to[1]=='5', open=to[0]&&!closed&&mock_open_name(to);
  /* A person, or a closed group's words: the core's sealing doors. */
  if(to[0]&&!open&&!react[0]&&!(wd[0]&&closed)){
    if(wd[0]){ rc=hal_xprs_withdraw(to,strlen(to),wd,strlen(wd)); g_post_r[0]=0; return rc==0?2:0; }
    if(ed[0]) rc=hal_xprs_edit(to,strlen(to),ed,strlen(ed),text,strlen(text),w&1u,id,cap);
    else rc=hal_xprs_message(to,strlen(to),text,strlen(text),w,id,cap);
    g_post_r[0]=0; return rc;
  }
  if(!to[0]&&!react[0]&&!wd[0]&&!ed[0]){
    rc=hal_xprs_broadcast(text,strlen(text),sc,strlen(sc),r,strlen(r),id,cap);
    g_post_r[0]=0; return rc;
  }
  /* Everything else is a plain packet, composed as XprsSend._plain does. */
  char self[24]=""; uint32_t sl=hal_identity(self,sizeof self-1); self[sl]=0;
  char ts[24]; xprs_stamp(ts,sizeof ts,(unsigned long long)hal_time_epoch());
  static char pk[2600]; pk[0]=0;
  pkt_put(pk,sizeof pk,"t",react[0]?"reaction":"message"); pkt_put(pk,sizeof pk,"f",self);
  pkt_put(pk,sizeof pk,"d",to); pkt_put(pk,sizeof pk,"ts",ts);
  if(!to[0]&&strcmp(sc,"global")) pkt_put(pk,sizeof pk,"scope",sc);
  if(react[0]){ pkt_put(pk,sizeof pk,strcmp(react,"like")?"remove":"add","like"); pkt_put(pk,sizeof pk,"r",r); }
  else if(wd[0]){ pkt_put(pk,sizeof pk,"r",wd); pkt_put(pk,sizeof pk,"remove","message"); }
  else if(ed[0]) pkt_put(pk,sizeof pk,"edit",ed);
  else pkt_put(pk,sizeof pk,"r",r);
  pkt_put(pk,sizeof pk,"m",text);
  unsigned pn=pkt_end(pk,sizeof pk);
  char wid[8]="";
  rc=hal_xprs_send(pk,pn,wid,sizeof wid);
  g_post_r[0]=0;
  if(rc==-2) return -2;
  if(rc!=0) return 0;
  snprintf(id,cap,"%s",wid);
  return 2;
}
static char g_reads[2048]; static int g_reads_n=0;
const char* mock_reads(void){ return g_reads; }
int mock_reads_count(void){ return g_reads_n; }
void mock_reads_clear(void){ g_reads[0]=0; g_reads_n=0; }
int32_t hal_xprs_read(const char* id,uint32_t l){ if(g_hk_read) return g_hk_read(id,l); (void)l; size_t u=strlen(g_reads); snprintf(g_reads+u,sizeof(g_reads)-u,"[%s]",id); g_reads_n++; return 0; }
/* The room a row is in, as the core files it: its packet's scope:. */
static const char* mock_row_scope(const char* row, size_t len){
  static char r[4096]; char sc[16];
  snprintf(r,sizeof r,"%.*s",(int)len,row);
  pkt_get(r,"scope",sc,sizeof sc);
  if(!strcmp(sc,"local")) return "local";
  if(!strcmp(sc,"regional")) return "regional";
  return "global";
}
/* Answers what the core's hal_xprs_history answers for `scope`: only the rows
 * of that room. Without a scope, everything, as the old core did. */
/* One station's answer (hal_xprs_station), set by a test per call. */
static char g_st_call[8][24], g_st_ans[8][256]; static int g_st_n;
void mock_station_set(const char* call,const char* ans){
  for(int i=0;i<g_st_n;i++) if(!strcmp(g_st_call[i],call)){ snprintf(g_st_ans[i],sizeof g_st_ans[i],"%s",ans); return; }
  if(g_st_n<8){ snprintf(g_st_call[g_st_n],24,"%s",call); snprintf(g_st_ans[g_st_n],256,"%s",ans); g_st_n++; } }
void mock_station_clear(void){ g_st_n=0; }
int32_t hal_xprs_station(const char* c,uint32_t cl,char* o,uint32_t cap){
  for(int i=0;i<g_st_n;i++) if(strlen(g_st_call[i])==cl&&!memcmp(g_st_call[i],c,cl)){
    uint32_t n=strlen(g_st_ans[i]); if(n>cap) return -(int32_t)n; memcpy(o,g_st_ans[i],n); return n; }
  return 0; }
/* The `only:` of every history ask, newest last: the core's cue to fetch. */
static char g_hist_only[512];
const char* mock_history_only(void){ return g_hist_only; }
void mock_history_only_clear(void){ g_hist_only[0]=0; }
/* Every history ask as it was made, one per line, newest last. */
static char g_hist_asks[8192];
const char* mock_history_asks(void){ return g_hist_asks; }
void mock_history_asks_clear(void){ g_hist_asks[0]=0; }
int32_t hal_xprs_history(const char* q,uint32_t ql,char* o,uint32_t cap){
  { size_t n=strlen(g_hist_asks); if(q&&n+ql+2<sizeof(g_hist_asks)){ memcpy(g_hist_asks+n,q,ql); g_hist_asks[n+ql]='\n'; g_hist_asks[n+ql+1]=0; } }
  { const char* oq=q?memmem(q,ql,"\"only\":\"",8):0;
    if(oq){ oq+=8; size_t n=strlen(g_hist_only); while(n<sizeof(g_hist_only)-2&&*oq&&*oq!='"'&&oq<q+ql) g_hist_only[n++]=*oq++; g_hist_only[n++]=' '; g_hist_only[n]=0; } }
  char scope[16]=""; const char* sq=q?memmem(q,ql,"\"scope\":\"",9):0;
  if(sq){ sq+=9; size_t i=0; while(i<sizeof(scope)-1&&sq[i]&&sq[i]!='"'&&sq<q+ql){ scope[i]=sq[i]; i++; } scope[i]=0; }
  /* And the window: the core answers the newest `limit` rows and no more,
   * which is what makes a room that out-talks another able to hide it. */
  int limit=200; const char* lq=q?memmem(q,ql,"\"limit\":",8):0; if(lq) limit=atoi(lq+8);
  /* And one addressee (`to:[X]`), as the core filters it; an empty one
   * (the rooms by range) is left to the scope above. */
  char to[16]=""; const char* tq=q?memmem(q,ql,"\"to\":[\"",7):0;
  if(tq){ tq+=7; size_t i=0; while(i<sizeof(to)-1&&tq[i]&&tq[i]!='"'&&tq<q+ql){ to[i]=tq[i]; i++; } to[i]=0; }
  static char out[sizeof(g_history)]; size_t n=0; out[n++]='['; int taken=0;
  const char* p=g_history; int depth=0, instr=0; const char* start=0; int first=1;
  for(; *p; p++){
    if(instr){ if(*p=='\\'&&p[1]) p++; else if(*p=='"') instr=0; continue; }
    if(*p=='"'){ instr=1; continue; }
    if(*p=='{'){ if(depth++==0) start=p; continue; }
    if(*p=='}'&&--depth==0&&start){
      size_t len=(size_t)(p-start)+1;
      int to_ok=1;
      if(to[0]){ char key[32]; snprintf(key,sizeof key,"\"to\":\"%s\"",to); to_ok=memmem(start,len,key,strlen(key))!=0; }
      if(to_ok&&taken<limit&&(!scope[0]||strcmp(mock_row_scope(start,len),scope)==0)){
        taken++;
        if(!first) out[n++]=','; first=0;
        if(n+len>=sizeof(out)-2) break;
        memcpy(out+n,start,len); n+=len;
      }
      start=0;
    }
  }
  out[n++]=']'; out[n]=0;
  if(n>cap) return -(int32_t)n; memcpy(o,out,n); return (int32_t)n;
}
static char g_groups[2048] = "[]";
void mock_set_groups(const char* json){ snprintf(g_groups,sizeof(g_groups),"%s",json&&json[0]?json:"[]"); }
int32_t hal_xprs_groups(char* o,uint32_t cap){ if(g_hk_groups) return g_hk_groups(o,cap); uint32_t n=strlen(g_groups); if(n>cap) return -(int32_t)n; memcpy(o,g_groups,n); return n; }
static char g_roster[40000] = "[]";
void mock_set_roster(const char* json){ snprintf(g_roster,sizeof(g_roster),"%s",json&&json[0]?json:"[]"); }

/* ---- open groups (XPRS.md 10.10.4): a stand-in for the core's record ----
 * An open group is any group name that is not "*" and not an X5 callsign.
 * The mock keeps one group's moderators (who appointed whom), what was
 * removed, and what this station's own person is there: 0 nobody, 3 a
 * moderator of the group, 4 a moderator of the public rooms. Dismissing
 * takes the line, as the core does. */
static struct { char call[16], by[16]; } g_og_mods[8];
static int g_og_n, g_og_self;
static char g_og_removed[400];
static char g_og_noted[8][16]; static int g_og_nnoted;
/* The host takes a group with or without its '#', as the wapp passes both. */
static int og_is(const char* g,uint32_t gl){ if(gl&&g[0]=='#'){ g++; gl--; } return gl>=1 && !(gl==1&&g[0]=='*') && !(gl>=2&&g[0]=='X'&&g[1]=='5'); }
void mock_og_reset(int self_role){ g_og_n=0; g_og_self=self_role; g_og_removed[0]=0; g_og_nnoted=0; }
void mock_og_self(int role){ g_og_self=role; }
void mock_og_mod(const char* call,const char* by){ if(g_og_n<8){ snprintf(g_og_mods[g_og_n].call,16,"%s",call); snprintf(g_og_mods[g_og_n].by,16,"%s",by); g_og_n++; } }
void mock_og_removed(const char* id){ size_t n=strlen(g_og_removed); snprintf(g_og_removed+n,sizeof(g_og_removed)-n,"%s{\"id\":\"*%s\",\"kind\":\"remove\",\"target\":\"%s\",\"signer\":\"\",\"srole\":\"mod\",\"ts\":0,\"text\":\"\"}",n?",":"",id,id); }
int mock_og_is_mod(const char* call){ for(int i=0;i<g_og_n;i++) if(!strcmp(g_og_mods[i].call,call)) return 1; return 0; }
int mock_og_noted(const char* call){ for(int i=0;i<g_og_nnoted;i++) if(!strcmp(g_og_noted[i],call)) return 1; return 0; }
int mock_og_notes(void){ return g_og_nnoted; }
void mock_og_note(const char* to,uint32_t tl){ if(g_og_nnoted<8) snprintf(g_og_noted[g_og_nnoted++],16,"%.*s",(int)tl,to); }
static int og_under(const char* call,const char* top){
  char at[16]; snprintf(at,sizeof(at),"%s",call);
  for(int hop=0;hop<8;hop++){
    const char* by=0;
    for(int i=0;i<g_og_n;i++) if(!strcmp(g_og_mods[i].call,at)) by=g_og_mods[i].by;
    if(!by||!strcmp(by,"*")) return 0;
    if(!strcmp(by,top)) return 1;
    snprintf(at,sizeof(at),"%s",by);
  }
  return 0;
}
static void og_drop(const char* call){
  char gone[8][16]; int ng=0;
  snprintf(gone[ng++],16,"%s",call);
  for(int i=0;i<g_og_n;i++) if(og_under(g_og_mods[i].call,call)&&ng<8) snprintf(gone[ng++],16,"%s",g_og_mods[i].call);
  for(int k=0;k<ng;k++) for(int i=0;i<g_og_n;i++) if(!strcmp(g_og_mods[i].call,gone[k])){ g_og_mods[i]=g_og_mods[g_og_n-1]; g_og_n--; break; }
}
static int32_t og_roster(char* o,uint32_t cap){
  char b[900]; int n=0; n+=snprintf(b+n,sizeof(b)-n,"[");
  for(int i=0;i<g_og_n;i++) n+=snprintf(b+n,sizeof(b)-n,"%s{\"call\":\"%s\",\"role\":\"mod\",\"state\":\"member\",\"by\":\"%s\"}",i?",":"",g_og_mods[i].call,g_og_mods[i].by);
  n+=snprintf(b+n,sizeof(b)-n,"]");
  if((uint32_t)n>cap) return -n;
  memcpy(o,b,n); return n;
}
static int32_t og_appoint(const char* c,uint32_t cl,int32_t on){
  char call[16]; snprintf(call,sizeof(call),"%.*s",(int)cl,c);
  if(!g_og_self) return -2;
  if(on){ if(!mock_og_is_mod(call)) mock_og_mod(call,g_og_self==4?"*":"X1TEST"); return 0; }
  if(!mock_og_is_mod(call)) return -1;
  if(g_og_self!=4 && !og_under(call,"X1TEST")) return -2;
  og_drop(call);
  return 0;
}
int32_t hal_xprs_group_roster(const char* g,uint32_t gl,char* o,uint32_t cap){ if(g_hk_roster) return g_hk_roster(g,gl,o,cap); if(og_is(g,gl)) return og_roster(o,cap); (void)g;(void)gl; uint32_t n=strlen(g_roster); if(n>cap) return -(int32_t)n; memcpy(o,g_roster,n); return n; }
/* Minting is the core's; the mock hands back a fixed callsign, adds the group
 * to what hal_xprs_groups reports with us as admin (as the core does), and
 * remembers the nick it was asked for. -1 when a test says no profile is open. */
static char g_created_nick[64]; static int g_create_fail=0;
const char* mock_created_nick(void){ return g_created_nick; }
void mock_set_create_fail(int f){ g_create_fail=f; }
int32_t hal_xprs_group_create(const char* n,uint32_t nl,char* o,uint32_t cap){ if(g_create_fail) return -1; uint32_t k=nl<sizeof(g_created_nick)-1?nl:sizeof(g_created_nick)-1; memcpy(g_created_nick,n,k); g_created_nick[k]=0; snprintf(g_groups,sizeof(g_groups),"[{\"call\":\"X5NEWG\",\"nick\":\"%s\",\"role\":\"admin\",\"admin\":true}]",g_created_nick); const char* c="X5NEWG"; uint32_t m=strlen(c); if(m>cap) return -1; memcpy(o,c,m); if(m<cap) o[m]=0; return m; }
/* The admin hands a group over (10.6); the mock records "<group>:<call>". */
static char g_handed[64]; static int32_t g_handover_rc=0;
const char* mock_handed(void){ return g_handed; }
void mock_set_handover_rc(int32_t rc){ g_handover_rc=rc; }
int32_t hal_xprs_group_handover(const char* g,uint32_t gl,const char* c,uint32_t cl){ snprintf(g_handed,sizeof(g_handed),"%.*s:%.*s",(int)gl,g,(int)cl,c); return g_handover_rc; }
/* The core signs the offer; the mock records "<group>:<call>" and answers
 * what the test set (-1 = not the admin). */
static char g_invited[64]; static int32_t g_invite_rc=0;
const char* mock_invited(void){ return g_invited; }
void mock_set_invite_rc(int32_t rc){ g_invite_rc=rc; g_invited[0]=0; }
int32_t hal_xprs_group_invite(const char* g,uint32_t gl,const char* c,uint32_t cl){ if(g_hk_invite) return g_hk_invite(g,gl,c,cl); snprintf(g_invited,sizeof(g_invited),"%.*s:%.*s",(int)gl,g,(int)cl,c); return g_invite_rc; }
static char g_private[32];
const char* mock_private(void){ return g_private; }
int32_t hal_xprs_group_private(const char* g,uint32_t gl,int32_t on){ snprintf(g_private,sizeof(g_private),"%.*s:%d",(int)gl,g,(int)on); return 0; }
int32_t hal_xprs_group_appoint(const char* g,uint32_t gl,const char* c,uint32_t cl,int32_t on){ if(og_is(g,gl)) return og_appoint(c,cl,on); return 0; }
static char g_follow[64];
const char* mock_follow(void){ return g_follow; }
int32_t hal_xprs_follow(const char* c,uint32_t cl,int32_t on){ snprintf(g_follow,sizeof(g_follow),"%.*s:%d",(int)cl,c,(int)on); return 0; }
static char g_removed[64]; static char g_left[24];
const char* mock_removed(void){ return g_removed; }
const char* mock_left(void){ return g_left; }
int32_t hal_xprs_group_remove(const char* g,uint32_t gl,const char* c,uint32_t cl){ snprintf(g_removed,sizeof(g_removed),"%.*s:%.*s",(int)gl,g,(int)cl,c); return 0; }
int32_t hal_xprs_group_leave(const char* g,uint32_t gl){ snprintf(g_left,sizeof(g_left),"%.*s",(int)gl,g); return 0; }
/* The member's own half: the mock records the group and, on success, turns
 * our role in what hal_xprs_groups reports from invited into member. */
static char g_accepted[16]; static int32_t g_accept_rc=0;
const char* mock_accepted(void){ return g_accepted; }
void mock_set_accept_rc(int32_t rc){ g_accept_rc=rc; g_accepted[0]=0; }
int32_t hal_xprs_group_accept(const char* g,uint32_t gl){ if(g_hk_accept) return g_hk_accept(g,gl); snprintf(g_accepted,sizeof(g_accepted),"%.*s",(int)gl,g); if(g_accept_rc==0){ char* r=strstr(g_groups,"\"invited\""); if(r){ memmove(r+8,r+9,strlen(r+9)+1); memcpy(r,"\"member\"",8); } } return g_accept_rc; }
/* A folder (XPRS.md 10.2) and a group's picture (6.3.2) are the core's to
 * mint and sign; single-node tests read back what was asked. */
static char g_folder_ask[96]; static char g_picture_ask[160];
const char* mock_folder_ask(void){ return g_folder_ask; }
const char* mock_picture_ask(void){ return g_picture_ask; }
int32_t hal_xprs_group_folder(const char* p,uint32_t pl,const char* n,uint32_t nl,char* o,uint32_t cap){ if(g_hk_folder) return g_hk_folder(p,pl,n,nl,o,cap); snprintf(g_folder_ask,sizeof(g_folder_ask),"%.*s:%.*s",(int)pl,p,(int)nl,n); const char* c="X5FOLD"; uint32_t m=strlen(c); if(m>cap) return -1; memcpy(o,c,m); if(m<cap) o[m]=0; return m; }
int32_t hal_xprs_group_picture(const char* g,uint32_t gl,const char* t,uint32_t tl){ if(g_hk_picture) return g_hk_picture(g,gl,t,tl); snprintf(g_picture_ask,sizeof(g_picture_ask),"%.*s:%.*s",(int)gl,g,(int)tl,t); return 0; }
/* The groups ranking: what the test hands back (12.9.7). */
const char *g_rank_json = "{\"sources\":0,\"rows\":[]}";
int32_t hal_xprs_group_rank(const char* b,uint32_t bl,char* o,uint32_t cap){ (void)b;(void)bl; uint32_t n=(uint32_t)strlen(g_rank_json); if(n>cap) return -(int32_t)n; memcpy(o,g_rank_json,n); return (int32_t)n; }
/* Closing a group to posts, read back as "<group>:<0|1>". */
char g_closed_ask[32];
int32_t hal_xprs_group_closed(const char* g,uint32_t gl,int32_t on){ snprintf(g_closed_ask,sizeof(g_closed_ask),"%.*s:%d",(int)gl,g,(int)on); return 0; }
/* A rename, read back by the test as "<group>:<nick>". */
char g_rename_ask[64];
int32_t hal_xprs_group_rename(const char* g,uint32_t gl,const char* n,uint32_t nl){ snprintf(g_rename_ask,sizeof(g_rename_ask),"%.*s:%.*s",(int)gl,g,(int)nl,n); return 0; }
/* XPRS.md 7.8: correcting and withdrawing, and a moderator's acts. Single-node
 * tests read back what was asked; sim.c installs the hooks to network them. */
int32_t (*g_hk_edit)(const char*,uint32_t,const char*,uint32_t,const char*,uint32_t,uint32_t,char*,uint32_t) = 0;
int32_t (*g_hk_withdraw)(const char*,uint32_t,const char*,uint32_t) = 0;
int32_t (*g_hk_moderation)(const char*,uint32_t,char*,uint32_t) = 0;
int32_t (*g_hk_role_at)(const char*,uint32_t,const char*,uint32_t,uint32_t) = 0;
int32_t (*g_hk_moderate)(const char*,uint32_t,const char*,uint32_t,const char*,uint32_t,uint32_t) = 0;
static char g_edit_ask[1100]; static char g_withdraw_ask[96]; static char g_moderate_ask[1100];
static char g_moderation[4096] = "[]"; static char g_roles[512];
const char* mock_edit_ask(void){ return g_edit_ask; }
const char* mock_withdraw_ask(void){ return g_withdraw_ask; }
const char* mock_moderate_ask(void){ return g_moderate_ask; }
void mock_edit_clear(void){ g_edit_ask[0]=0; g_withdraw_ask[0]=0; g_moderate_ask[0]=0; }
/* "X1PZ4Q=2,X32DVA=3": what each callsign is at any moment. */
void mock_set_roles(const char* spec){ snprintf(g_roles,sizeof(g_roles),"%s",spec?spec:""); }
void mock_set_moderation(const char* json){ snprintf(g_moderation,sizeof(g_moderation),"%s",json&&json[0]?json:"[]"); }
int32_t hal_xprs_edit(const char* to,uint32_t tl,const char* orig,uint32_t ol,const char* t,uint32_t l,uint32_t priv,char* id,uint32_t cap){
  if(g_hk_edit) return g_hk_edit(to,tl,orig,ol,t,l,priv,id,cap);
  snprintf(g_edit_ask,sizeof(g_edit_ask),"%.*s|%.*s|%.*s|%u",(int)tl,to,(int)ol,orig,(int)l,t,priv);
  if(tl>=2&&to[0]=='X'&&to[1]=='5'){ char d[64],e[32],m[1200]; snprintf(d,sizeof d,"%.*s",(int)tl,to); snprintf(e,sizeof e,"%.*s",(int)ol,orig); snprintf(m,sizeof m,"%.*s",(int)l,t); note_packet("message",d,e,m); }
  int fx=mock_is_foreign(to,tl);
  if(fx&&priv) return -3;
  snprintf(id,cap,"m%05d",++g_bcast_n);
  return fx?3:(priv?1:2);
}
int32_t hal_xprs_withdraw(const char* to,uint32_t tl,const char* orig,uint32_t ol){
  if(g_hk_withdraw) return g_hk_withdraw(to,tl,orig,ol);
  snprintf(g_withdraw_ask,sizeof(g_withdraw_ask),"%.*s|%.*s",(int)tl,to,(int)ol,orig);
  return 0;
}
/* The public rooms, the group "*" (XPRS.md 10.10.3): what the listed
 * moderators removed, and whether this station's own key is listed. As the
 * core does, a removal this station signs is known here at once. */
static char g_pub_removed[400]; static int g_pub_listed;
void mock_public_reset(int listed){ g_pub_removed[0]=0; g_pub_listed=listed; }
void mock_public_removed(const char* id){
  size_t n=strlen(g_pub_removed);
  snprintf(g_pub_removed+n,sizeof(g_pub_removed)-n,"%s{\"id\":\"*%s\",\"kind\":\"remove\",\"target\":\"%s\",\"signer\":\"\",\"srole\":\"mod\",\"ts\":0,\"text\":\"\"}",n?",":"",id,id);
}
static int mock_is_public(const char* g,uint32_t gl){ return gl==1&&g[0]=='*'; }
int32_t hal_xprs_group_moderation(const char* g,uint32_t gl,char* o,uint32_t cap){
  if(g_hk_moderation) return g_hk_moderation(g,gl,o,cap);
  if(!mock_is_public(g,gl)&&og_is(g,gl)){
    int w=snprintf(o,cap,"[%s]",g_og_removed);
    return w>=(int)cap ? -w : w;
  }
  if(mock_is_public(g,gl)){
    int w=snprintf(o,cap,"[%s]",g_pub_removed);
    return w>=(int)cap ? -w : w;
  }
  uint32_t n=strlen(g_moderation);
  if(n>cap) return -(int32_t)n;
  memcpy(o,g_moderation,n);
  return (int32_t)n;
}
int32_t hal_xprs_group_role_at(const char* g,uint32_t gl,const char* c,uint32_t cl,uint32_t ts){
  if(g_hk_role_at) return g_hk_role_at(g,gl,c,cl,ts);
  if(mock_is_public(g,gl)) return (g_pub_listed && cl==6 && !strncmp(c,"X1TEST",6)) ? 3 : 0;
  if(og_is(g,gl)){ char call[16]; snprintf(call,sizeof(call),"%.*s",(int)cl,c); if(!strcmp(call,"X1TEST")) return g_og_self; return mock_og_is_mod(call)?3:0; }
  (void)g;(void)gl;(void)ts;
  const char* p=g_roles;
  while(*p){
    const char* e=strchr(p,'=');
    if(!e) break;
    if((uint32_t)(e-p)==cl && !strncmp(p,c,cl)) return atoi(e+1);
    p=strchr(e,',');
    if(!p) break;
    p++;
  }
  return 0;
}
int32_t hal_xprs_group_moderate(const char* g,uint32_t gl,const char* tg,uint32_t tgl,const char* t,uint32_t l,uint32_t kind){
  if(g_hk_moderate) return g_hk_moderate(g,gl,tg,tgl,t,l,kind);
  snprintf(g_moderate_ask,sizeof(g_moderate_ask),"%.*s|%.*s|%.*s|%u",(int)gl,g,(int)tgl,tg,(int)l,t,kind);
  if(!mock_is_public(g,gl)&&og_is(g,gl)){
    if(kind!=2) return -1;
    if(!g_og_self) return -2;
    char id[16]; snprintf(id,sizeof(id),"%.*s",(int)tgl,tg);
    mock_og_removed(id);
    return 0;
  }
  if(mock_is_public(g,gl)){
    if(kind!=2) return -1;
    if(!g_pub_listed) return -2;
    char id[16]; snprintf(id,sizeof(id),"%.*s",(int)tgl,tg);
    mock_public_removed(id);
    return 0;
  }
  return 0;
}
/* hal_xprs_names: who is known by name (the core's archive names, filled by
 * its archivers). A fixed set filtered by `q` as the core does: any part of
 * the callsign or the name, any case. The last query is kept for the tests. */
static char g_names_q[256];
const char* mock_names_query(void){ return g_names_q; }
static int mock_icontains(const char* hay, const char* needle){
  if(!needle[0]) return 1;
  for(const char* h=hay; *h; h++){
    const char* a=h; const char* b=needle;
    while(*a && *b && tolower((unsigned char)*a)==tolower((unsigned char)*b)){ a++; b++; }
    if(!*b) return 1;
  }
  return 0;
}
int32_t hal_xprs_names(const char* q,uint32_t ql,char* o,uint32_t cap){
  uint32_t k=ql<sizeof(g_names_q)-1?ql:sizeof(g_names_q)-1; memcpy(g_names_q,q,k); g_names_q[k]=0;
  char want[64]=""; const char* p=strstr(g_names_q,"\"q\":\"");
  if(p){ p+=5; int j=0; while(*p && *p!='"' && j<63) want[j++]=*p++; want[j]=0; }
  static const struct { const char* call; const char* nick; const char* kind; } rows[] = {
    {"X5BOOK","Book club","group"}, {"X1ANA","Ana","user"}, {"X3MAST","Hill mast","station"},
    {"X1NEAR","Near","user"}, {"X1MEZA","Meza","user"} };
  char out[2048]="["; int first=1;
  for(unsigned i=0;i<sizeof(rows)/sizeof(rows[0]);i++){
    if(!mock_icontains(rows[i].call,want) && !mock_icontains(rows[i].nick,want)) continue;
    char r[200]; snprintf(r,sizeof(r),"%s{\"call\":\"%s\",\"nick\":\"%s\",\"kind\":\"%s\",\"ts\":%llu}",
      first?"":",",rows[i].call,rows[i].nick,rows[i].kind,(unsigned long long)(hal_time_epoch()-7200));
    strncat(out,r,sizeof(out)-strlen(out)-2); first=0;
  }
  strcat(out,"]");
  uint32_t n=strlen(out); if(n>cap) return -(int32_t)n; memcpy(o,out,n); return n;
}
int32_t hal_xprs_stations(char* o,uint32_t cap){ const char* s="[{\"title\":\"Heard over the air (2)\",\"items\":[{\"id\":\"X1NEAR\",\"title\":\"X1NEAR\",\"subtitle\":\"BLE - -40 dBm - 3 packets\",\"tags\":[\"seen 20s ago\",\"BLE\",\"peers 2\"],\"kind\":\"user\",\"nick\":\"Near\"},{\"id\":\"X3STAT\",\"title\":\"X3STAT\",\"subtitle\":\"LAN\",\"tags\":[\"seen 9s ago\",\"LAN\"],\"kind\":\"station\"},{\"id\":\"X1TEST\",\"title\":\"X1TEST\",\"subtitle\":\"BLE\",\"tags\":[\"seen 5s ago\",\"BLE\"],\"kind\":\"user\"}]},{\"title\":\"Heard this hour (1)\",\"items\":[{\"id\":\"X1EARLIER\",\"title\":\"X1EARLIER\",\"subtitle\":\"LAN\",\"tags\":[\"seen 40m ago\",\"LAN\"],\"kind\":\"user\"}]},{\"title\":\"On Reticulum (1)\",\"items\":[{\"id\":\"X1FAR\",\"title\":\"X1FAR\",\"subtitle\":\"RNS\",\"tags\":[\"seen 3m ago\",\"RNS\"],\"kind\":\"user\"}]}]"; uint32_t n=strlen(s); if(n>cap) return -(int32_t)n; memcpy(o,s,n); return n; }
int32_t hal_mesh_devices(char* o,uint32_t cap){ const char* s="[{\"title\":\"Nearby\",\"items\":[{\"id\":\"X1NEAR\",\"title\":\"X1NEAR\",\"subtitle\":\"phone\"}]},{\"title\":\"Multi-hop\",\"items\":[{\"id\":\"X1FAR\",\"title\":\"X1FAR\"}]}]"; uint32_t n=strlen(s); if(n>cap) return -(int32_t)n; memcpy(o,s,n); return n; }
int32_t hal_people_directory(const char* q,uint32_t ql,char* o,uint32_t cap){ (void)q;(void)ql; const char* s="[{\"kind\":\"xprs\",\"callsign\":\"X1PEER\",\"nick\":\"Peer\",\"live\":true}]"; uint32_t n=strlen(s); if(n>cap) return -2; memcpy(o,s,n); return n; }

/* ---- hal_db_*: sdk/hal_db_zx.c, on zx ---- */
void mock_query_cap(uint32_t c){ hal_db_zx_query_cap(c); }   /* tests can force -2 */
