#define PROMETHEUS_WASM
#include "../src/main.cpp"
extern "C" {
const char* prometheus_bestmove(const char* fen,int depth){
    static std::string result;Board board;
    if(!fen||!loadFen(board,fen)){result="0000";return result.c_str();}
    stopSearch=false;nodes=0;timeLimitMs=1800;searchStart=std::chrono::steady_clock::now();Move best;
    for(int d=1;d<=std::clamp(depth,1,12);++d){negamax(board,d,-INF,INF,0);auto key=hashBoard(board);const auto&e=tt[key%(1<<20)];if(e.key==key&&e.best.valid())best=e.best;}
    result=best.valid()?moveUci(best):"0000";return result.c_str();
}
int prometheus_evaluate(const char* fen){Board b;if(!fen||!loadFen(b,fen))return 0;return evaluate(b);}
int prometheus_nodes(){return static_cast<int>(std::min<uint64_t>(nodes.load(),2147483647ULL));}
}
