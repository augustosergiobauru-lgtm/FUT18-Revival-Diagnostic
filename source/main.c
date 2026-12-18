/* Original diagnostic client. Only its own private-lab HTTPS API. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <curl/curl.h>
#ifdef __SWITCH__
#include <switch.h>
#endif

#define MAX_RESPONSE 8192
typedef struct { char host[64]; unsigned port; char token[44]; } Config;
typedef struct { unsigned char body[MAX_RESPONSE+1]; size_t used; } Buffer;

static int local_ipv4(const char *host) {
    unsigned a,b,c,d; char trailing;
    if (sscanf(host,"%u.%u.%u.%u%c",&a,&b,&c,&d,&trailing)!=4 ||
        a>255||b>255||c>255||d>255) return 0;
    char normalized[64];
    snprintf(normalized,sizeof normalized,"%u.%u.%u.%u",a,b,c,d);
    if (strcmp(host,normalized)!=0) return 0;
    return a==10 || (a==172 && b>=16 && b<=31) ||
           (a==192 && b==168) || (a==127 && b==0 && c==0 && d==1);
}
static int line(FILE *f,char *dst,size_t cap) {
    if (!fgets(dst,(int)cap,f)) return 0;
    size_t n=strlen(dst);
    if (!n || dst[n-1]!='\n') return 0;
    dst[--n]=0; if (n && dst[n-1]=='\r') dst[--n]=0;
    return n>0;
}
/* The token includes a newline in the file, so read it into a larger temporary buffer. */
static int read_config(const char *path,Config *cfg) {
    FILE *f=fopen(path,"rb");
    char port[16], tok[64], trailing;
    if (!f) return 0;
    int ok=line(f,cfg->host,sizeof cfg->host) && line(f,port,sizeof port) &&
        line(f,tok,sizeof tok) && fgetc(f)==EOF;
    fclose(f);
    if (!ok || !local_ipv4(cfg->host) || sscanf(port,"%u%c",&cfg->port,&trailing)!=1 ||
        cfg->port<1024 || cfg->port>65535 || strlen(tok)!=43) return 0;
    for (size_t i=0;i<43;i++) {
        unsigned char c=(unsigned char)tok[i];
        if (!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-')) return 0;
    }
    memcpy(cfg->token,tok,44);
    memset(tok,0,sizeof tok);
    return 1;
}
static size_t receive(char *ptr,size_t size,size_t count,void *opaque) {
    Buffer *b=opaque;
    if (size && count>MAX_RESPONSE/size) return 0;
    size_t n=size*count;
    if (n>MAX_RESPONSE-b->used) return 0;
    memcpy(b->body+b->used,ptr,n); b->used+=n; b->body[b->used]=0;
    return n;
}
static int request(const Config *cfg,const char *ca,const char *path) {
    CURL *c=curl_easy_init();
    if (!c) return 1;
    char url[192], auth[80];
    Buffer buf={0};
    struct curl_slist *headers=NULL;
    long status=0;
    CURLcode rc=CURLE_FAILED_INIT;
    snprintf(url,sizeof url,"https://%s:%u%s",cfg->host,cfg->port,path);
    snprintf(auth,sizeof auth,"Authorization: Bearer %s",cfg->token);
    headers=curl_slist_append(NULL,auth);
    if (!headers) goto done;
#define SET(o,v) do { rc=curl_easy_setopt(c,(o),(v)); if(rc!=CURLE_OK) goto done; } while(0)
    SET(CURLOPT_URL,url);
    SET(CURLOPT_HTTPHEADER,headers);
    SET(CURLOPT_CAINFO,ca);
    SET(CURLOPT_SSL_VERIFYPEER,1L);
    SET(CURLOPT_SSL_VERIFYHOST,2L);
    SET(CURLOPT_SSLVERSION,CURL_SSLVERSION_TLSv1_2);
#if LIBCURL_VERSION_NUM >= 0x075500
    SET(CURLOPT_PROTOCOLS_STR,"https");
#else
    SET(CURLOPT_PROTOCOLS,(long)CURLPROTO_HTTPS);
#endif
    SET(CURLOPT_FOLLOWLOCATION,0L);
    SET(CURLOPT_PROXY,"");
    SET(CURLOPT_CONNECTTIMEOUT,5L);
    SET(CURLOPT_TIMEOUT,10L);
    SET(CURLOPT_NOSIGNAL,1L);
    SET(CURLOPT_WRITEFUNCTION,receive);
    SET(CURLOPT_WRITEDATA,&buf);
    rc=curl_easy_perform(c);
    if(rc==CURLE_OK) {
        rc=curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
        if(rc==CURLE_OK) printf("%s HTTP %ld\n",path,status);
        if(rc==CURLE_OK && status==200) {
            /* Local response is bounded and terminal control characters are not emitted. */
            for(size_t i=0;i<buf.used;i++) {
                unsigned char ch=buf.body[i];
                putchar(ch>=32&&ch<127?ch:' ');
            }
            putchar('\n');
        }
    }
done:
    if(rc!=CURLE_OK) printf("HTTPS failed (%d): %s\n",(int)rc,curl_easy_strerror(rc));
    curl_slist_free_all(headers);
    curl_easy_cleanup(c);
    memset(auth,0,sizeof auth);
    return rc==CURLE_OK && status==200 ? 0 : 1;
#undef SET
}
static int run(const char *config,const char *ca) {
    Config cfg={0};
    if(!read_config(config,&cfg)) { puts("Invalid private-lab configuration."); return 1; }
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK) return 1;
    int result=request(&cfg,ca,"/lab/v1/health");
    if(!result) result=request(&cfg,ca,"/lab/v1/audit");
    curl_global_cleanup();
    memset(&cfg,0,sizeof cfg);
    return result;
}
int main(int argc,char **argv) {
#ifdef __SWITCH__
    (void)argc; (void)argv;
    consoleInit(NULL);
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad; padInitializeDefault(&pad);
    if(R_SUCCEEDED(socketInitializeDefault())) {
        run("sdmc:/switch/revival-diagnostic/client.conf","sdmc:/switch/revival-diagnostic/ca.pem");
        socketExit();
    } else puts("Network initialization failed.");
    puts("Press + to exit.");
    while(appletMainLoop()) { padUpdate(&pad); if(padGetButtonsDown(&pad)&HidNpadButton_Plus) break; consoleUpdate(NULL); }
    consoleExit(NULL);
    return 0;
#else
    if(argc!=3) { puts("usage: diagnostic CONFIG CA"); return 2; }
    return run(argv[1],argv[2]);
#endif
}
