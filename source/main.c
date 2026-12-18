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
typedef struct { const char *title; const char *path; } Page;
static const Page pages[] = {
    {"Clube", "/lab/v2/club"}, {"Carteira", "/lab/v2/wallet"},
    {"Inventario", "/lab/v2/inventory"}, {"Elenco", "/lab/v2/lineup"},
    {"Temporada", "/lab/v2/season"}, {"Integridade", "/lab/v2/audit"}
};
#define PAGE_COUNT (sizeof pages / sizeof pages[0])
#define VISIBLE_LINES 18
static int request(const Config *cfg,const char *ca,const char *path,Buffer *buf) {
    memset(buf,0,sizeof *buf);
    CURL *c=curl_easy_init();
    if (!c) {
        strcpy((char*)buf->body,"Falha ao iniciar HTTPS.\n");
        buf->used=strlen((char*)buf->body);
        return 1;
    }
    char url[192], auth[80];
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
    SET(CURLOPT_WRITEDATA,buf);
    rc=curl_easy_perform(c);
    if(rc==CURLE_OK) {
        char *type=NULL;
        rc=curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
        if(rc==CURLE_OK && status==200) {
            rc=curl_easy_getinfo(c,CURLINFO_CONTENT_TYPE,&type);
            if(rc==CURLE_OK && (!type || strcmp(type,"text/plain; charset=us-ascii"))) {
                status=0;
            }
        }
    }
done:
    if(rc!=CURLE_OK || status!=200) {
        if(rc!=CURLE_OK)
            snprintf((char*)buf->body,sizeof buf->body,"HTTPS falhou (%d): %s\n",(int)rc,curl_easy_strerror(rc));
        else if(status)
            snprintf((char*)buf->body,sizeof buf->body,"HTTP %ld - consulte a sessao do laboratorio.\n",status);
        else
            snprintf((char*)buf->body,sizeof buf->body,"Resposta incompativel. Use servidor v0.2.\n");
        buf->used=strlen((char*)buf->body);
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(c);
    memset(auth,0,sizeof auth);
    return rc==CURLE_OK && status==200 ? 0 : 1;
#undef SET
}
static void print_page(const Buffer *buf,size_t offset,size_t maxlines) {
    size_t line_no=0, col=0;
    for(size_t i=0;i<buf->used && line_no<offset+maxlines;i++) {
        unsigned char ch=buf->body[i];
        if(line_no>=offset) {
            if(ch=='\n') putchar('\n');
            else if(col<72) putchar(ch>=32&&ch<127?ch:'?');
        }
        if(ch=='\n') { line_no++; col=0; }
        else col++;
    }
    if(col && line_no>=offset) putchar('\n');
}
#ifdef __SWITCH__
static size_t lines(const Buffer *b) {
    size_t n=0;
    for(size_t i=0;i<b->used;i++) if(b->body[i]=='\n') n++;
    if(b->used && b->body[b->used-1]!='\n') n++;
    return n;
}
static void screen(const Buffer *b,size_t page,size_t offset,int ok) {
    consoleClear();
    printf("REVIVAL | LABORATORIO INDEPENDENTE v0.2\n");
    printf("------------------------------------------------------------\n");
    printf("[%zu/%zu] %s | %s\n\n",page+1,PAGE_COUNT,pages[page].title,ok?"HTTPS 200":"Falha de conexao");
    print_page(b,offset,VISIBLE_LINES);
    puts("\n------------------------------------------------------------");
    puts("Esq/Dir: paginas   Cima/Baixo: rolar");
    puts("A: atualizar   +: sair");
    consoleUpdate(NULL);
}
static void wait_exit(PadState *pad) {
    puts("Pressione + para sair.");
    while(appletMainLoop()) {padUpdate(pad); if(padGetButtonsDown(pad)&HidNpadButton_Plus)break; consoleUpdate(NULL);}
}
#endif
int main(int argc,char **argv) {
    Config cfg={0};
    Buffer buf={0};
#ifdef __SWITCH__
    (void)argc; (void)argv;
    const char *ca="sdmc:/switch/revival-diagnostic-v02/ca.pem";
    consoleInit(NULL);
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad; padInitializeDefault(&pad);
    if(!read_config("sdmc:/switch/revival-diagnostic-v02/client.conf",&cfg)) {
        puts("Configuracao ausente ou invalida em /switch/revival-diagnostic-v02/");
        wait_exit(&pad); consoleExit(NULL); return 1;
    }
    if(R_FAILED(socketInitializeDefault())) {
        puts("Falha ao iniciar rede."); wait_exit(&pad); consoleExit(NULL); return 1;
    }
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK) {socketExit(); consoleExit(NULL); return 1;}
    size_t page=0,offset=0;
    int refresh=1,redraw=1,ok=0;
    while(appletMainLoop()) {
        padUpdate(&pad);
        u64 down=padGetButtonsDown(&pad);
        if(down&HidNpadButton_Plus) break;
        if(down&HidNpadButton_Left) { page=(page+PAGE_COUNT-1)%PAGE_COUNT; refresh=1; }
        if(down&HidNpadButton_Right) { page=(page+1)%PAGE_COUNT; refresh=1; }
        if(down&HidNpadButton_A) refresh=1;
        if(refresh) {
            consoleClear(); printf("Consultando %s...\n",pages[page].title); consoleUpdate(NULL);
            ok=!request(&cfg,ca,pages[page].path,&buf);
            offset=0; refresh=0; redraw=1;
        }
        if((down&HidNpadButton_Up)&&offset>0) {offset--;redraw=1;}
        if((down&HidNpadButton_Down)&&offset+VISIBLE_LINES<lines(&buf)) {offset++;redraw=1;}
        if(redraw) {screen(&buf,page,offset,ok);redraw=0;}
        else consoleUpdate(NULL);
    }
    curl_global_cleanup(); memset(&cfg,0,sizeof cfg); socketExit(); consoleExit(NULL); return 0;
#else
    if(argc!=3) { puts("usage: diagnostic CONFIG CA"); return 2; }
    if(!read_config(argv[1],&cfg)) {puts("Invalid private-lab configuration.");return 1;}
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK) return 1;
    int result=0;
    for(size_t i=0;i<PAGE_COUNT;i++) {
        printf("%s\n",pages[i].title);
        if(request(&cfg,argv[2],pages[i].path,&buf)) result=1;
        print_page(&buf,0,MAX_RESPONSE);
        if(result) break;
    }
    curl_global_cleanup(); memset(&cfg,0,sizeof cfg); return result;
#endif
}
