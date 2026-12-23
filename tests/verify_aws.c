/*
 * Rebuild the experiment from KMA minute observations. No replay, minute,
 * comparison, recommendation or precomputed kma_check CSV is used as input.
 * First argument: a directory of SHA-256-verified KMA HTML or --offline.
 * Second argument: an empty workspace containing data/ and results/.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef long long Stamp;
enum { TIMES=79, GAUGES=4, COLS=6, WIDTH=16 };
static const int station[GAUGES]={565,631,367,512};
static const char head[]="kst,station,rn15_mm,rn60_mm,rn3h_mm,rn6h_mm,rn12h_mm,rn_day_mm\n";
static const char base[]="https://www.weather.go.kr/cgi-bin/aws/nph-aws_txt_min?";
static const char suffix[]="&0&MINDB_01M&0&0&K";
static char page[2097152];
static Stamp current;
static void require(int ok,const char *s){
    if(!ok){fprintf(stderr,"KMA input error at %012lld: %s\n",current,s);exit(EXIT_FAILURE);}
}
static FILE *open_file(const char *dir,const char *name,const char *mode){
    char path[4096];
    int n=snprintf(path,sizeof path,"%s/%s",dir,name);
    require(n>0 && n<(int)sizeof path,"path too long");
    FILE *f=fopen(path,mode);
    if(!f){perror(path);exit(EXIT_FAILURE);}
    return f;
}
static void done(FILE *f){
    require(!ferror(f) && fclose(f)==0,"I/O error");
}
/* KMA spells a missing reading as a dot. Represent mm in exact tenths. */
static int tenths(const char *s){
    if(!strcmp(s,".")) return -1;
    require(isdigit((unsigned char)*s),"invalid precipitation");
    int a=0;
    while(isdigit((unsigned char)*s)){
        a=a*10+*s++-'0';
        require(a<=1000,"precipitation out of range");
    }
    int d=0;
    if(*s=='.'){
        ++s;
        require(isdigit((unsigned char)*s),"missing fractional digit");
        d=*s++-'0';
    }
    require(!*s && 10*a+d<=10000,"invalid precipitation precision");
    return 10*a+d;
}
static void load_page(const char *src,const char *name){
    FILE *f=open_file(src,name,"rb");
    size_t sz=fread(page,1,sizeof page-1,f);
    require(feof(f) && sz && !memchr(page,0,sz),"invalid HTML size or encoding");
    page[sz]=0; done(f);
    char label[60];
    snprintf(label,sizeof label,"2024.08.%02d.%02d:%02d</span>",
             (int)(current/10000%100),(int)(current/100%100),(int)(current%100));
    require(strstr(page,label)!=NULL,"KST label mismatch");
    /* Explicit check of adjacent 15-, 60-minute and 3-hour headers in CP949. */
    const char *header="<td>\xb0\xad\xbc\xf6" "15</td><td>\xb0\xad\xbc\xf6" "60</td><td>\xb0\xad\xbc\xf6" "3H</td>";
    require(strstr(page,header)!=NULL,"unknown KMA rain column layout");
}
static void read_html(int st,char v[COLS][WIDTH]){
    char needle[80];
    snprintf(needle,sizeof needle,"stn_select(%d);'>%d</a>",st,st);
    const char *p=strstr(page,needle);
    require(p && !strstr(p+strlen(needle),needle),"absent or duplicated station code");
    const char *end=strstr(p,"</tr>");
    require(end!=NULL,"unterminated row");
    /* After id: station name, elevation, rain indicator, RN15, RN60, ... */
    for(int i=-3;i<COLS;++i){
        p=strstr(p,"</td>");
        require(p && p<end,"missing cell");
        p=strstr(p+5,"<td");
        require(p && p<end,"missing field");
        p=strchr(p,'>');
        require(p && p<end,"malformed field");
        ++p;
        if(i<0)continue;
        const char *q=strstr(p,"</td>");
        require(q && q<end && q>p && q-p<WIDTH,"invalid field size");
        memcpy(v[i],p,(size_t)(q-p));v[i][q-p]=0;
    }
}
static void read_csv(FILE *file,int st,char v[COLS][WIDTH]){
    char line[256],prefix[48];
    require(fgets(line,sizeof line,file)!=NULL,"station data missing");
    int n=snprintf(prefix,sizeof prefix,"%lld,%d,",current,st);
    require(!strncmp(line,prefix,(size_t)n),"station or timestamp mismatch");
    char *p=line+n;
    for(int i=0;i<COLS;i++){
        char *q=strchr(p,i==COLS-1?'\n':',');
        require(q && q>p && q-p<WIDTH,"invalid station data");
        memcpy(v[i],p,(size_t)(q-p));v[i][q-p]=0;p=q+1;
    }
    require(!*p,"unexpected trailing data");
}
static int on_grid(int delta){
    int absolute=abs(delta);
    return absolute==60 || absolute==45 || absolute==30 ||
           (absolute<=20 && absolute%5==0);
}
int main(int argc,char **argv){
    require(argc==3,"usage: verify_aws <HTML directory|--offline> <output directory>");
    const int offline=!strcmp(argv[1],"--offline");
    const char *out=argv[2];
    char line[1024];
    int high[2],when[2];
    FILE *tide=open_file("data","forecast.csv","rb");
    require(fgets(line,sizeof line,tide)!=NULL,"missing tide header");
    for(int i=0;i<2;i++){
        int day,h,m;
        require(fgets(line,sizeof line,tide) && sscanf(line,"2024-08-%d,%d:%d,%d,",&day,&h,&m,&high[i])==4
           && day==22+i && h>=0 && h<24 && m>=0 && m<60 && high[i]>=0 && high[i]<=2000,"tide row");
        when[i]=60*h+m;
    }
    require(fgetc(tide)==EOF,"unexpected tide row");done(tide);
    Stamp photos[12];
    FILE *ph=open_file("data","photos.csv","rb");
    require(fgets(line,sizeof line,ph)!=NULL,"missing photo header");
    for(int i=0;i<12;i++)require(fgets(line,sizeof line,ph) && sscanf(line,"%lld,",&photos[i])==1,"photo time");
    done(ph);
    FILE *manifest=open_file("results","kma_raw.sha256","rb");
    FILE *station_in=NULL;
    if(offline){
        station_in=open_file("data","aws_precip.csv","rb");
        require(fgets(line,sizeof line,station_in) && !strcmp(line,head),"station header");
    }
    FILE *station_out=open_file(out,"data/aws_precip.csv","wb");
    FILE *replay=open_file(out,"data/replay.csv","wb");
    FILE *minute=open_file(out,"data/minute.csv","wb");
    FILE *check=open_file(out,"results/kma_check.csv","wb");
    fputs(head,station_out);
    fputs("\xef\xbb\xbf" "time_KST,day,minute_of_day,offset_min,in_grid,has_photo,high_cm,r565_tenth_mm,r631_tenth_mm,r367_tenth_mm,r512_tenth_mm\r\n",replay);
    fputs("\xef\xbb\xbf" "time_KST,minute_of_day,r565_tenth_mm,r631_tenth_mm,r367_tenth_mm,r512_tenth_mm,html_sha256,source_url\r\n",minute);
    fputs("kst,siheung_565,songdo_631,sinhyeon_367,yeonsu_512,matching_fields\n",check);
    int basic=0,extra=0,missing=0,overlap=0,within=0;
    for(int i=0;i<TIMES;i++){
        char digest[65],file[32],more;
        Stamp t;
        require(fgets(line,sizeof line,manifest) &&
          sscanf(line,"%64[0-9a-f] %31s %c",digest,file,&more)==2 &&
          strlen(digest)==64 && strlen(file)==17 && !strcmp(file+12,".html") &&
          strspn(file,"0123456789")==12 && sscanf(file,"%12lld",&t)==1 &&
          t>current && t/10000>=20240822 && t/10000<=20240823 &&
          t%100<60 && t/100%100<24,"manifest row");
        current=t;
        if(!offline) load_page(argv[1],file);
        int rain[GAUGES];
        for(int g=0;g<GAUGES;g++){
            char v[COLS][WIDTH];
            if(offline)read_csv(station_in,station[g],v);
            else read_html(station[g],v);
            fprintf(station_out,"%lld,%d",t,station[g]);
            for(int k=0;k<COLS;k++){
                int x=tenths(v[k]);
                if(k==1)rain[g]=x;
                fprintf(station_out,",%s",v[k]);
            }
            fputc('\n',station_out);
            missing+=rain[g]==-1;
        }
        int day=(int)(t/10000%100),j=day-22;
        int minutes=(int)(60*(t/100%100)+t%100),delta=minutes-when[j];
        int grid=on_grid(delta),photo=0;
        for(int k=0;k<12;k++) photo |= t==photos[k];
        int add=t>=202408230606LL && t<=202408230649LL;
        require(grid||photo||add,"unplanned time");
        within+=abs(delta)<=60;
        char values[80];
        snprintf(values,sizeof values,"%d,%d,%d,%d",rain[0],rain[1],rain[2],rain[3]);
        fprintf(check,"%lld,%s,4\n",t,values);
        if(grid||photo){
            ++basic;overlap+=add;
            fprintf(replay,"%lld,%d,%d,%d,%d,%d,%d,%s\r\n",t,day,minutes,delta,grid,photo,high[j],values);
        }
        if(add){
            ++extra;
            fprintf(minute,"%lld,%d,%s,%s,%s%lld%s\r\n",t,minutes,values,digest,base,t,suffix);
        }
    }
    require(fgetc(manifest)==EOF,"extra timestamp");done(manifest);
    if(station_in){require(fgetc(station_in)==EOF,"extra station row");done(station_in);}
    done(station_out);done(replay);done(minute);done(check);
    require(basic==40 && extra==44 && overlap==5 && within==76 && missing==23,"unexpected sampling or missing fields");
    printf("Rebuilt from %s: 79 KST timestamps x 4 stations, RN60 missing=%d.\n",
           offline?"AWS rain fields (offline, no HTML check)":"KMA HTML",missing);
    printf("Rebuilt inputs: %d + %d - %d = 79 timestamps; %d within +/-60 min.\n",basic,extra,overlap,within);
    return 0;
}
