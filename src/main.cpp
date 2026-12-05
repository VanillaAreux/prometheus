#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace {
constexpr int EMPTY=0, WP=1, WN=2, WB=3, WR=4, WQ=5, WK=6;
constexpr int BP=7, BN=8, BB=9, BR=10, BQ=11, BK=12;
constexpr int INF=32000, MATE=30000;
const std::string START_FEN="rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

struct Move {
    int from=-1, to=-1, promo=0;
    bool ep=false, castle=false;
    bool operator==(const Move& o) const { return from==o.from && to==o.to && promo==o.promo; }
    bool valid() const { return from>=0 && to>=0; }
};
struct Undo {
    int captured=0, ep=-1, castle=0, half=0, full=1, kingW=-1, kingB=-1;
};
struct Board {
    std::array<int,128> sq{};
    int side=1, castle=15, ep=-1, half=0, full=1, kingW=116, kingB=4;
    Board(){ sq.fill(EMPTY); }
};
int color(int p){ return p==EMPTY?0:(p<=WK?1:-1); }
bool on(int s){ return s>=0 && s<128 && !(s&0x88); }
int fileOf(int s){ return s&7; }
int rankOf(int s){ return s>>4; }
int parseSquare(const std::string& s){ if(s.size()!=2||s[0]<'a'||s[0]>'h'||s[1]<'1'||s[1]>'8') return -1; return (8-(s[1]-'0'))*16+(s[0]-'a'); }
std::string squareName(int s){ if(!on(s)) return "-"; return std::string(1,char('a'+fileOf(s)))+char('8'-rankOf(s)); }
int pieceFromChar(char c){
    switch(c){case 'P':return WP;case 'N':return WN;case 'B':return WB;case 'R':return WR;case 'Q':return WQ;case 'K':return WK;
    case 'p':return BP;case 'n':return BN;case 'b':return BB;case 'r':return BR;case 'q':return BQ;case 'k':return BK;default:return EMPTY;}
}
char pieceChar(int p){ const char* x=" PNBRQKpnbrqk"; return p>=0&&p<=12?x[p]:'?'; }

bool loadFen(Board& b,const std::string& fen){
    b=Board(); std::istringstream in(fen); std::string placement,turn,rights,eps;
    if(!(in>>placement>>turn>>rights>>eps)) return false;
    int half=0,full=1; in>>half>>full;
    int r=0,f=0;
    for(char c:placement){
        if(c=='/'){ if(f!=8) return false; ++r; f=0; }
        else if(c>='1'&&c<='8') f+=c-'0';
        else { int p=pieceFromChar(c); if(!p||f>=8||r>=8) return false; int s=r*16+f++; b.sq[s]=p; if(p==WK)b.kingW=s;if(p==BK)b.kingB=s; }
        if(f>8) return false;
    }
    if(r!=7||f!=8||b.kingW<0||b.kingB<0) return false;
    b.side=turn=="w"?1:turn=="b"?-1:0; if(!b.side)return false;
    b.castle=0; if(rights.find('K')!=std::string::npos)b.castle|=1; if(rights.find('Q')!=std::string::npos)b.castle|=2;
    if(rights.find('k')!=std::string::npos)b.castle|=4; if(rights.find('q')!=std::string::npos)b.castle|=8;
    b.ep=eps=="-"?-1:parseSquare(eps); if(eps!="-"&&b.ep<0)return false;
    b.half=std::max(0,half);b.full=std::max(1,full);return true;
}
bool attacked(const Board& b,int target,int by){
    int pawn=by==1?WP:BP, step=by==1?-16:16;
    for(int d:{step-1,step+1}) if(on(target-d)&&b.sq[target-d]==pawn)return true;
    const int knight=by==1?WN:BN;
    for(int d:{-33,-31,-18,-14,14,18,31,33})if(on(target+d)&&b.sq[target+d]==knight)return true;
    const int king=by==1?WK:BK;
    for(int d:{-17,-16,-15,-1,1,15,16,17})if(on(target+d)&&b.sq[target+d]==king)return true;
    for(int d:{-17,-15,15,17}){
        for(int s=target+d;on(s);s+=d){int p=b.sq[s];if(p){if(color(p)==by&&(p==(by==1?WB:BB)||p==(by==1?WQ:BQ)))return true;break;}}
    }
    for(int d:{-16,-1,1,16}){
        for(int s=target+d;on(s);s+=d){int p=b.sq[s];if(p){if(color(p)==by&&(p==(by==1?WR:BR)||p==(by==1?WQ:BQ)))return true;break;}}
    }
    return false;
}
bool inCheck(const Board& b,int side){return attacked(b,side==1?b.kingW:b.kingB,-side);}
void makeMove(Board& b,const Move& m,Undo& u){
    int p=b.sq[m.from];u.captured=m.ep?b.sq[m.to+(b.side==1?16:-16)]:b.sq[m.to];
    u.ep=b.ep;u.castle=b.castle;u.half=b.half;u.full=b.full;u.kingW=b.kingW;u.kingB=b.kingB;
    b.sq[m.from]=EMPTY;
    if(m.ep)b.sq[m.to+(b.side==1?16:-16)]=EMPTY;
    b.sq[m.to]=m.promo?(b.side==1?m.promo:m.promo+6):p;
    if(p==WK)b.kingW=m.to;if(p==BK)b.kingB=m.to;
    if(m.castle){if(m.to>m.from){int rf=m.from+3;b.sq[m.from+1]=b.sq[rf];b.sq[rf]=EMPTY;}else{int rf=m.from-4;b.sq[m.from-1]=b.sq[rf];b.sq[rf]=EMPTY;}}
    if(p==WK)b.castle&=~3;if(p==BK)b.castle&=~12;
    if(m.from==119||m.to==119)b.castle&=~1;if(m.from==112||m.to==112)b.castle&=~2;
    if(m.from==7||m.to==7)b.castle&=~4;if(m.from==0||m.to==0)b.castle&=~8;
    b.ep=(p==WP&&m.to-m.from==-32)?m.from-16:(p==BP&&m.to-m.from==32)?m.from+16:-1;
    b.half=(p==WP||p==BP||u.captured)?0:b.half+1;
    if(b.side==-1)++b.full;b.side=-b.side;
}
void unmakeMove(Board& b,const Move& m,const Undo& u){
    b.side=-b.side;int p=b.sq[m.to];b.sq[m.from]=(m.promo?(b.side==1?WP:BP):p);b.sq[m.to]=m.ep?EMPTY:u.captured;
    if(m.ep)b.sq[m.to+(b.side==1?16:-16)]=u.captured;
    if(m.castle){if(m.to>m.from){int rf=m.from+3;b.sq[rf]=b.sq[m.from+1];b.sq[m.from+1]=EMPTY;}else{int rf=m.from-4;b.sq[rf]=b.sq[m.from-1];b.sq[m.from-1]=EMPTY;}}
    b.ep=u.ep;b.castle=u.castle;b.half=u.half;b.full=u.full;b.kingW=u.kingW;b.kingB=u.kingB;
}
std::vector<Move> pseudo(const Board& b){
    std::vector<Move> out;
    auto add=[&](int f,int t,bool ep=false,bool castle=false){int p=b.sq[f];if(b.sq[t]&&color(b.sq[t])==b.side)return;if(b.sq[t]&&(b.sq[t]==WK||b.sq[t]==BK))return;
        if((p==WP&&rankOf(t)==0)||(p==BP&&rankOf(t)==7)){for(int q:{WQ,WR,WB,WN})out.push_back({f,t,q,ep,castle});}
        else out.push_back({f,t,0,ep,castle});};
    for(int f=0;f<128;++f){if(!on(f))continue;int p=b.sq[f];if(color(p)!=b.side)continue;
        if(p==WP||p==BP){int step=p==WP?-16:16,t=f+step;if(on(t)&&!b.sq[t]){add(f,t);int start=p==WP?6:1,u=t+step;if(rankOf(f)==start&&!b.sq[u])add(f,u);}
            for(int d:{-1,1}){int x=t+d;if(on(x)&&((b.sq[x]&&color(b.sq[x])==-b.side)||x==b.ep))add(f,x,x==b.ep&&b.sq[x]==EMPTY);}
        }else{
            std::vector<int> ds;bool slide=false;
            if(p==WN||p==BN)ds={-33,-31,-18,-14,14,18,31,33};
            else if(p==WK||p==BK)ds={-17,-16,-15,-1,1,15,16,17};
            else if(p==WB||p==BB){ds={-17,-15,15,17};slide=true;}
            else if(p==WR||p==BR){ds={-16,-1,1,16};slide=true;}
            else {ds={-17,-16,-15,-1,1,15,16,17};slide=true;}
            for(int d:ds)for(int t=f+d;on(t);t+=d){if(color(b.sq[t])==b.side)break;add(f,t);if(b.sq[t]||!slide)break;}
            if(p==WK&&f==116&&!inCheck(b,1)){
                if((b.castle&1)&&b.sq[119]==WR&&!b.sq[117]&&!b.sq[118]&&!attacked(b,117,-1)&&!attacked(b,118,-1))out.push_back({f,118,0,false,true});
                if((b.castle&2)&&b.sq[112]==WR&&!b.sq[115]&&!b.sq[114]&&!b.sq[113]&&!attacked(b,115,-1)&&!attacked(b,114,-1))out.push_back({f,114,0,false,true});
            }
            if(p==BK&&f==4&&!inCheck(b,-1)){
                if((b.castle&4)&&b.sq[7]==BR&&!b.sq[5]&&!b.sq[6]&&!attacked(b,5,1)&&!attacked(b,6,1))out.push_back({f,6,0,false,true});
                if((b.castle&8)&&b.sq[0]==BR&&!b.sq[1]&&!b.sq[2]&&!b.sq[3]&&!attacked(b,3,1)&&!attacked(b,2,1))out.push_back({f,2,0,false,true});
            }
        }
    }return out;
}
std::vector<Move> legal(Board& b){auto ps=pseudo(b);std::vector<Move> out;for(auto m:ps){Undo u;makeMove(b,m,u);bool ok=!inCheck(b,-b.side);unmakeMove(b,m,u);if(ok)out.push_back(m);}return out;}
std::string moveUci(const Move& m){std::string s=squareName(m.from)+squareName(m.to);if(m.promo){char c=m.promo==WQ?'q':m.promo==WR?'r':m.promo==WB?'b':'n';s+=c;}return s;}
bool parseUciMove(Board& b,const std::string& text,Move& result){for(auto m:legal(b))if(moveUci(m)==text){result=m;return true;}return false;}
uint64_t hashBoard(const Board& b){
    uint64_t h=1469598103934665603ULL;auto mix=[&](uint64_t x){h^=x;h*=1099511628211ULL;};
    for(int i=0;i<128;++i)if(on(i))mix(uint64_t(b.sq[i]+1)*uint64_t(i+1));
    mix(b.side+2);mix(b.castle);mix(b.ep+2);return h;
}
int value(int p){static int v[]={0,100,320,335,500,900,0,100,320,335,500,900,0};return v[p];}
int evaluate(const Board& b){
    int score=0,bishops[2]={0,0},pawns[2][8]{},rooks[2][8]{};
    for(int s=0;s<128;++s)if(on(s)&&b.sq[s]){
        int p=b.sq[s],c=color(p),si=c==1?0:1,pt=p>6?p-6:p,f=fileOf(s),r=rankOf(s);
        score+=c*value(p);
        int center=7-(std::abs(3-f)+std::abs(3-r));
        if(pt==WN)score+=c*center*7;
        if(pt==WB){score+=c*center*5;++bishops[si];}
        if(pt==WP){score+=c*((c==1?6-r:r-1)*7);++pawns[si][f];}
        if(pt==WR)++rooks[si][f];
        if(pt==WK){
            int shield=0,forward=c==1?-1:1;
            for(int df=-1;df<=1;++df){int ff=f+df,rr=r+forward;if(ff>=0&&ff<8&&rr>=0&&rr<8&&b.sq[rr*16+ff]==(c==1?WP:BP))++shield;}
            score+=c*shield*9;
        }
    }
    for(int si=0;si<2;++si){
        int c=si==0?1:-1;if(bishops[si]>=2)score+=c*28;
        for(int f=0;f<8;++f){
            if(pawns[si][f]>1)score-=c*(pawns[si][f]-1)*13;
            if(rooks[si][f]){bool own=pawns[si][f]>0,enemy=pawns[1-si][f]>0;if(!own&&!enemy)score+=c*22;else if(!own)score+=c*10;}
            if(pawns[si][f]&&(f==0||pawns[si][f-1]==0)&&(f==7||pawns[si][f+1]==0))score-=c*11;
        }
    }
    return b.side*score;
}
struct TTEntry{uint64_t key=0;int depth=-1,score=0,flag=0;Move best;};
std::array<TTEntry,1<<20> tt;
std::array<std::array<Move,2>,128> killers{};
int historyHeuristic[2][128][128]{};
std::atomic<bool> stopSearch{false};std::atomic<uint64_t> nodes{0};
std::chrono::steady_clock::time_point searchStart;int timeLimitMs=0;
bool timeUp(){return stopSearch.load()||(timeLimitMs>0&&std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-searchStart).count()>=timeLimitMs);}
bool insufficientMaterial(const Board& b){
    int minors=0,bishops=0,bishopColor=-1;
    for(int s=0;s<128;++s)if(on(s)){
        int p=b.sq[s];if(!p)continue;
        int t=p>6?p-6:p;
        if(t==WP||t==WR||t==WQ)return false;
        if(t==WB){++minors;++bishops;int c=(fileOf(s)+rankOf(s))&1;if(bishopColor==-1)bishopColor=c;else if(bishopColor!=c)return false;}
        else if(t==WN)++minors;
    }
    return minors<=1||(bishops==minors&&bishops>0);
}
int qsearch(Board& b,int alpha,int beta,int ply){
    ++nodes;if((nodes.load()&1023)==0&&timeUp())return evaluate(b);
    bool check=inCheck(b,b.side);
    auto moves=legal(b);
    if(moves.empty())return check?-MATE+ply:0;
    if(b.half>=100||insufficientMaterial(b))return 0;
    if(!check){int stand=evaluate(b);if(stand>=beta)return beta;if(stand>alpha)alpha=stand;}
    std::vector<std::pair<int,Move>> candidates;
    for(auto m:moves)if(check||b.sq[m.to]||m.ep||m.promo){
        int victim=m.ep?(b.side==1?BP:WP):b.sq[m.to];
        candidates.push_back({value(victim)+(m.promo?800:0),m});
    }
    std::sort(candidates.begin(),candidates.end(),[](auto&a,auto&b){return a.first>b.first;});
    for(auto &it:candidates){Undo u;makeMove(b,it.second,u);if(inCheck(b,-b.side)){unmakeMove(b,it.second,u);continue;}int score=-qsearch(b,-beta,-alpha,ply+1);unmakeMove(b,it.second,u);if(score>=beta)return beta;if(score>alpha)alpha=score;if(timeUp())break;}
    return alpha;
}
int negamax(Board& b,int depth,int alpha,int beta,int ply){
    if(timeUp())return evaluate(b);
    if(depth<=0)return qsearch(b,alpha,beta,ply);
    ++nodes;int original=alpha;uint64_t key=hashBoard(b);TTEntry& e=tt[key%(1<<20)];Move ttMove;
    if(e.key==key){ttMove=e.best;if(e.depth>=depth){if(e.flag==0)return e.score;if(e.flag==1&&e.score<=alpha)return alpha;if(e.flag==2&&e.score>=beta)return beta;}}
    bool check=inCheck(b,b.side);if(check&&depth<64)++depth;
    auto moves=legal(b);if(moves.empty())return check?-MATE+ply:0;
    if(b.half>=100)return 0;
    auto scoreMove=[&](const Move&m){
        int s=0;if(m==ttMove)s+=1000000;bool capture=b.sq[m.to]||m.ep;
        if(capture)s+=10000+value(m.ep?(b.side==1?BP:WP):b.sq[m.to])-value(b.sq[m.from])/10;
        if(m.promo)s+=8000;
        if(!capture&&!m.promo){int si=b.side==1?0:1;s+=historyHeuristic[si][m.from][m.to];if(ply<128&&m==killers[ply][0])s+=7000;else if(ply<128&&m==killers[ply][1])s+=6000;}
        return s;
    };
    std::stable_sort(moves.begin(),moves.end(),[&](const Move&a,const Move&c){return scoreMove(a)>scoreMove(c);});
    Move best=moves[0];int bestScore=-INF;
    for(auto m:moves){
        bool quiet=!b.sq[m.to]&&!m.ep&&!m.promo;
        Undo u;makeMove(b,m,u);int score=-negamax(b,depth-1,-beta,-alpha,ply+1);unmakeMove(b,m,u);
        if(score>bestScore){bestScore=score;best=m;}if(score>alpha)alpha=score;
        if(alpha>=beta){if(quiet&&ply<128){if(!(m==killers[ply][0])){killers[ply][1]=killers[ply][0];killers[ply][0]=m;}int si=b.side==1?0:1;historyHeuristic[si][m.from][m.to]=std::min(200000,historyHeuristic[si][m.from][m.to]+depth*depth*8);}break;}
        if(timeUp())break;
    }
    if(!timeUp()){e.key=key;e.depth=depth;e.score=bestScore;e.best=best;e.flag=bestScore<=original?1:bestScore>=beta?2:0;}
    return bestScore;
}
std::string pvLine(Board b,int maxPly=12){std::string out;for(int i=0;i<maxPly;++i){auto k=hashBoard(b);auto&e=tt[k%(1<<20)];if(e.key!=k||!e.best.valid())break;auto ms=legal(b);auto it=std::find(ms.begin(),ms.end(),e.best);if(it==ms.end())break;if(!out.empty())out+=' ';out+=moveUci(*it);Undo u;makeMove(b,*it,u);}return out;}
void search(Board root,int depth,int movetime){
    nodes=0;timeLimitMs=movetime;searchStart=std::chrono::steady_clock::now();Move best;int bestScore=0;
    for(int d=1;d<=depth&&!timeUp();++d){int score=negamax(root,d,-INF,INF,0);if(timeUp())break;uint64_t n=nodes.load();auto ms=std::max<int64_t>(1,std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-searchStart).count());
        auto k=hashBoard(root);auto&e=tt[k%(1<<20)];if(e.key==k&&e.best.valid())best=e.best;bestScore=score;
        std::cout<<"info depth "<<d<<" score cp "<<score<<" nodes "<<n<<" time "<<ms<<" nps "<<(n*1000/ms)<<" pv "<<pvLine(root)<<std::endl;
    }
    if(!best.valid()){auto ms=legal(root);if(!ms.empty())best=ms[0];}
    std::cout<<"bestmove "<<(best.valid()?moveUci(best):"0000")<<std::endl;
}
#ifndef PROMETHEUS_WASM
std::mutex outputMutex;
std::thread worker;
void stopWorker(){stopSearch=true;if(worker.joinable())worker.join();}
#endif
}

#ifndef PROMETHEUS_WASM
int main(){
    Board board;loadFen(board,START_FEN);std::string line;
    std::cout<<"info string Prometheus Chess Engine ready"<<std::endl;
    while(std::getline(std::cin,line)){
        std::istringstream in(line);std::string cmd;in>>cmd;
        if(cmd=="uci"){std::cout<<"id name Prometheus Chess Engine"<<std::endl<<"id author Prometheus Project"<<std::endl<<"option name Hash type spin default 16 min 1 max 1024"<<std::endl<<"uciok"<<std::endl;}
        else if(cmd=="isready")std::cout<<"readyok"<<std::endl;
        else if(cmd=="ucinewgame"){stopWorker();loadFen(board,START_FEN);for(auto&e:tt)e=TTEntry{};for(auto&k:killers)k={};for(auto&side:historyHeuristic)for(auto&from:side)for(int&v:from)v=0;}
        else if(cmd=="stop"){stopWorker();}
        else if(cmd=="quit"){stopWorker();break;}
        else if(cmd=="position"){
            stopWorker();std::string token;in>>token;
            if(token=="startpos")loadFen(board,START_FEN);
            else if(token=="fen"){std::string fen,part;for(int i=0;i<6&&in>>part;++i){if(i)fen+=' ';fen+=part;}if(!loadFen(board,fen)){std::cout<<"info string invalid FEN"<<std::endl;continue;}}
            else continue;
            if(in>>token&&token=="moves"){while(in>>token){Move m;if(!parseUciMove(board,token,m)){std::cout<<"info string ignored invalid move "<<token<<std::endl;break;}Undo u;makeMove(board,m,u);}}
        }
        else if(cmd=="go"){
            stopWorker();int depth=8,movetime=0;std::string token;
            while(in>>token){if(token=="depth")in>>depth;else if(token=="movetime")in>>movetime;else if(token=="infinite"){depth=64;}}
            stopSearch=false;Board copy=board;worker=std::thread(search,copy,std::clamp(depth,1,64),std::max(0,movetime));
        }
        else if(cmd=="d"){
            for(int r=0;r<8;++r){for(int f=0;f<8;++f)std::cout<<pieceChar(board.sq[r*16+f])<<' ';std::cout<<std::endl;}
        }
    }
    stopWorker();return 0;
}

#endif
