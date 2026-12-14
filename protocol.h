#ifndef PROTOCOL_H
#define PROTOCOL_H

#define MAX_CARDS   56
#define MAX_FRUITS  4
#define MAX_CLIENTS 2

struct cards{
    int fruit; //0~3
    int num;   //1~5
};

enum client_action{
    ACT_FLIP = 1,
    ACT_RING = 2,
    ACT_FOUL = 3
};

struct client_packet{
    int action;
    int round_id;
};

enum event_type{
    EVT_GAME_START = 0,
    EVT_FLIPPED,
    EVT_RING_SUCCESS,
    EVT_RING_FAIL,
    EVT_FOUL_PENALTY,
    EVT_GAME_OVER,
    EVT_OPPONENT_LEFT
};

struct game_packet{
    int running;
    int your_id;
    int current_turn;
    int deck_cnt[MAX_CLIENTS];
    int table_cnt[MAX_CLIENTS];
    struct cards top[MAX_CLIENTS];
    int round_id;
    int event_code;
    int event_player;
    int winner;
};

#endif


