#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <sys/wait.h>
#include <pthread.h>
#include <netdb.h>
#include <sys/types.h>
#include <signal.h>

#include "protocol.h"

typedef int SOCKET;
#define SOCKET_ERROR -1
#define INVALID_SOCKET -1

void err_quit(const char *msg)
{
	char *msgbuf = strerror(errno);
	printf("[%s] %s\n", msg, msgbuf);
	exit(1);
}

void err_display(const char *msg)
{
	char *msgbuf = strerror(errno);
	printf("[%s] %s\n", msg, msgbuf);
}

void err_display_code(int errcode)
{
	char *msgbuf = strerror(errcode);
	printf("[error] %s\n", msgbuf);
}

void game_play(SOCKET *client_sock_list);

#define SERVERPORT 9000
#define BUFSIZE 512

pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;
unsigned int client_cnt = 0;

pid_t pid;

int main(int argc, char *argv[])
{
    pid_t pid_temp;
    pid = getpid();
    signal(SIGPIPE, SIG_IGN);
    SOCKET client_sock_list[MAX_CLIENTS];

    SOCKET listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if(listen_sock == INVALID_SOCKET) err_quit("socket() error");

    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    //bind()
    struct sockaddr_in serveraddr;
    memset(&serveraddr, 0, sizeof(serveraddr));
    serveraddr.sin_family = AF_INET;
    serveraddr.sin_addr.s_addr = htonl(INADDR_ANY);
    serveraddr.sin_port = htons(SERVERPORT);
    
    if(bind(listen_sock, (struct sockaddr *)&serveraddr, sizeof(serveraddr)) == SOCKET_ERROR)
        err_quit("bind() error");
    if(listen(listen_sock, SOMAXCONN) == SOCKET_ERROR)
		err_quit("listen() error");

    SOCKET client_sock;
    struct sockaddr_in clientaddr;
    socklen_t addrlen;

    for(;;)
    {
        //accept()
        addrlen = sizeof(clientaddr);
        
        client_sock = accept(listen_sock, (struct sockaddr *)&clientaddr, &addrlen);

        if(client_sock == INVALID_SOCKET) {
            err_display("accept() error"); break;
        }
        client_sock_list[client_cnt] = client_sock;

        client_cnt++;
        
        printf("Connected client IP: %s\n", inet_ntoa(clientaddr.sin_addr));
        
        if(client_cnt == MAX_CLIENTS){
            pid_temp = fork(); 

            if(pid_temp == -1) {
		        printf("[%d] error: %s (%d)\n", pid, strerror(errno), __LINE__);
		        return EXIT_FAILURE;
	        }
	        else if(pid_temp == 0) {
		        close(listen_sock);
		        pid = getpid();
                printf("[%d] Game Start\n", pid);
		        game_play(client_sock_list);
		        close(client_sock_list[0]);
                close(client_sock_list[1]);
                exit(EXIT_SUCCESS);
	        }
	        else {
                pid_t pid_wait;
                int status;
                
                printf("[%d] waiting Game Over\n", pid);
                pid_wait = wait(&status);
                printf("[%d] pid %d has been terminated with status %#x\n", pid, pid_wait, status);
                close(client_sock_list[0]);
                close(client_sock_list[1]);
                client_cnt = 0;
            }

            printf("[%d] pid_temp = %d, ppid = %d\n", pid, pid_temp, getppid());
            printf("[%d] terminted\n", pid);
        }
    }
    close(listen_sock);
    pthread_mutex_destroy(&g_mutex);
    return EXIT_SUCCESS;
}

struct cards deck[MAX_CARDS] = {
    {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 2}, {0, 2}, {0, 2}, {0, 3}, {0, 3}, {0, 3}, {0, 4}, {0, 4}, {0, 5},
    {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 2}, {1, 2}, {1, 2}, {1, 3}, {1, 3}, {1, 3}, {1, 4}, {1, 4}, {1, 5},
    {2, 1}, {2, 1}, {2, 1}, {2, 1}, {2, 1}, {2, 2}, {2, 2}, {2, 2}, {2, 3}, {2, 3}, {2, 3}, {2, 4}, {2, 4}, {2, 5},
    {3, 1}, {3, 1}, {3, 1}, {3, 1}, {3, 1}, {3, 2}, {3, 2}, {3, 2}, {3, 3}, {3, 3}, {3, 3}, {3, 4}, {3, 4}, {3, 5}
};

struct card_queue{
    int cards[MAX_CARDS];
    int head;
    int tail;
    int count;
};

struct game_state{
    int running;
    int current_turn;
    int round_id;
    int winner;

    struct card_queue hand[MAX_CLIENTS];
    int table_cards[MAX_CLIENTS][MAX_CARDS];
    int table_cnt[MAX_CLIENTS];

    time_t last_foul_time[MAX_CLIENTS];
};

struct thread_arg{
    int player_id;
    SOCKET sock;
};

static SOCKET g_socks[MAX_CLIENTS];
static struct game_state g_state;

static void q_push(struct card_queue *q, int card_idx){
    if (q->count >= MAX_CARDS) return;
    q->cards[q->tail] = card_idx;
    q->tail = (q->tail + 1) % MAX_CARDS;
    q->count++;
}

static int q_pop(struct card_queue *q){
    if (q->count <= 0) return -1;
    int card = q->cards[q->head];
    q->head = (q->head + 1) % MAX_CARDS;
    q->count--;
    return card; 
}

static int is_bell_valid(void) {                                                                                                                                                    
    int sum[MAX_FRUITS] = {0};                                                                                                                                                      
    for (int p = 0; p < MAX_CLIENTS; p++) {                                                                                                                                         
        if (g_state.table_cnt[p] > 0) {                                                                                                                                             
            int idx = g_state.table_cards[p][g_state.table_cnt[p] - 1];                                                                                                             
            sum[deck[idx].fruit] += deck[idx].num;                                                                                                                                  
        }                                                                                                                                                                           
    }                                                                                                                                                                               
    for (int f = 0; f < MAX_FRUITS; f++) {                                                                                                                                          
        if (sum[f] == 5) return 1;                                                                                                                                                  
    }                                                                                                                                                                               
    return 0;                                                                                                                                                                       
} 

static int apply_penalty(int offender) {                                                                                                                                            
    int other = 1 - offender;                                                                                                                                                       
    int card = q_pop(&g_state.hand[offender]);                                                                                                                                      
    if (card >= 0) {                                                                                                                                                                
        q_push(&g_state.hand[other], card);                                                                                                                                         
    }                                                                                                                                                                               
                                                                                                                                                                                        
    // 손패가 0장이 되면 즉시 패배 규칙 (원하는 규칙에 따라 조정 가능)                                                                                                              
    if (g_state.hand[offender].count == 0) {                                                                                                                                        
        g_state.running = 0;                                                                                                                                                        
        g_state.winner = other;                                                                                                                                                     
        return EVT_GAME_OVER;                                                                                                                                                       
    }                                                                                                                                                                               
    return 0; // 계속 진행                                                                                                                                                          
}

static void broadcast_state(int event_code, int event_player) {                                                                                                                     
    struct game_packet pkt;                                                                                                                                                         
    memset(&pkt, 0, sizeof(pkt));                                                                                                                                                   
                                                                                                                                                                                        
    pkt.running = g_state.running;                                                                                                                                             
    pkt.current_turn = g_state.current_turn;                                                                                                                                        
    pkt.round_id = g_state.round_id;                                                                                                                                            
    pkt.event_code = event_code;                                                                                                                                                  
    pkt.event_player = event_player;                                                                                                                                                
    pkt.winner = g_state.winner;                                                                                                                                              
                                                                                                                                                                                        
    for (int p = 0; p < MAX_CLIENTS; p++) {                                                                                                                                         
        pkt.deck_cnt[p]  = g_state.hand[p].count;                                                                                                                                   
        pkt.table_cnt[p] = g_state.table_cnt[p];                                                                                                                                    
        if (g_state.table_cnt[p] > 0) {                                                                                                                                             
            int idx = g_state.table_cards[p][g_state.table_cnt[p] - 1];                                                                                                             
            pkt.top[p] = deck[idx];                                                                                                                                                 
        } else {                                                                                                                                                                    
            pkt.top[p].fruit = -1;                                                                                                                                                  
            pkt.top[p].num   = 0;                                                                                                                                                   
        }                                                                                                                                                                           
    }                                                                                                                                                                               
                                                                                                                                                                                        
    for (int p = 0; p < MAX_CLIENTS; p++) {
        pkt.your_id = p;
        send(g_socks[p], &pkt, sizeof(pkt), 0);
    }                                                                                                                                                                               
}

static void init_game(void)
{
    int all[MAX_CARDS];                                                                                                                                                             
    memset(&g_state, 0, sizeof(g_state));                                                                                                                                           
    g_state.running = 1;                                                                                                                                                            
    g_state.current_turn = 0;                                                                                                                                                       
    g_state.winner = -1;                                                                                                                                                            
                                                                                                                                                                                        
    for (int i = 0; i < MAX_CARDS; i++) all[i] = i;                                                                                                                                 
                                                                                                                                                                                        
    srand((unsigned int)time(NULL));                                                                                                                                                
    for (int i = MAX_CARDS - 1; i > 0; i--) {                                                                                                                                       
        int j = rand() % (i + 1);                                                                                                                                                   
        int tmp = all[i]; all[i] = all[j]; all[j] = tmp;                                                                                                                            
    }                                                                                                                                                                               
                                                                                                                                                                                        
    for (int i = 0; i < MAX_CARDS / 2; i++) q_push(&g_state.hand[0], all[i]);                                                                                                       
    for (int i = MAX_CARDS / 2; i < MAX_CARDS; i++) q_push(&g_state.hand[1], all[i]);  
}

void *client_thread(void *arg)                                                                                                                                                      
{                                                                                                                                                                                   
    struct thread_arg *targ = (struct thread_arg *)arg;                                                                                                                             
    int id    = targ->player_id;                                                                                                                                                    
    int other = 1 - id;                                                                                                                                                             
    SOCKET sock = targ->sock;                                                                                                                                                       
    struct client_packet req;                                                                                                                                                       
                                                                                                                                                                                        
    while (1) {
        ssize_t r = recv(sock, &req, sizeof(req), 0);                                                                                                                                  
                                                                                                                                                                                        
        pthread_mutex_lock(&g_mutex);                                                                                                                                               
                                                                                                                                                                                        
        if (!g_state.running) {                                                                                                                                                     
            pthread_mutex_unlock(&g_mutex);                                                                                                                                         
            break;                                                                                                                                                                  
        }                                                                                                                                                                           
                                                                                                                                                                                        
        if (r <= 0) { // 연결 끊김                                                                                                                                                  
            g_state.running = 0;                                                                                                                                                    
            g_state.winner  = other;                                                                                                                                                
            broadcast_state(EVT_OPPONENT_LEFT, id);                                                                                                                                 
            shutdown(g_socks[other], SHUT_RDWR); // 상대 스레드 recv() 깨우기                                                                                                       
            pthread_mutex_unlock(&g_mutex);                                                                                                                                         
            break;                                                                                                                                                                  
        }                                                                                                                                                                           
                                                                                                                                                                                        
        if (req.action == ACT_FLIP) {
            if (g_state.current_turn == id && g_state.hand[id].count > 0) {
                int card = q_pop(&g_state.hand[id]);
                g_state.table_cards[id][g_state.table_cnt[id]++] = card;

                // 양쪽 다 손패가 0장이고 종 조건도 아니면 교착 방지 종료
                if (g_state.hand[0].count == 0 && g_state.hand[1].count == 0 && !is_bell_valid()) {
                    g_state.running = 0;
                    g_state.winner  = -1;
                    broadcast_state(EVT_GAME_OVER, id);
                } else {
                    // 상대에게 카드가 있으면 턴 교대, 없으면 내 턴 유지
                    if (g_state.hand[other].count > 0)
                        g_state.current_turn = other;

                    broadcast_state(EVT_FLIPPED, id);
                }
            }
        }                                                                                                                                                                           
        else if (req.action == ACT_RING) {                                                                                                                                          
            // 직전 라운드의 늦은 종 입력이나 빈 테이블이면 억울한 헛종 방지                                                                                                        
            if (req.round_id != g_state.round_id ||                                                                                                                                 
                (g_state.table_cnt[0] == 0 && g_state.table_cnt[1] == 0)) {                                                                                                         
                pthread_mutex_unlock(&g_mutex);                                                                                                                                     
                continue;                                                                                                                                                           
            }                                                                                                                                                                       
                                                                                                                                                                                        
            if (is_bell_valid()) {                                                                                                                                                  
                // 테이블 모든 카드 획득                                                                                                                                            
                for (int p = 0; p < MAX_CLIENTS; p++) {                                                                                                                             
                    for (int k = 0; k < g_state.table_cnt[p]; k++) {                                                                                                                
                        q_push(&g_state.hand[id], g_state.table_cards[p][k]);                                                                                                       
                    }                                                                                                                                                               
                    g_state.table_cnt[p] = 0;                                                                                                                                       
                }                                                                                                                                                                   
                g_state.round_id++;                                                                                                                                                 
                g_state.current_turn = id;                                                                                                                                          
                                                                                                                                                                                        
                if (g_state.hand[other].count == 0) {                                                                                                                               
                    g_state.running = 0;                                                                                                                                            
                    g_state.winner  = id;                                                                                                                                           
                    broadcast_state(EVT_GAME_OVER, id);                                                                                                                             
                } else {                                                                                                                                                            
                    broadcast_state(EVT_RING_SUCCESS, id);                                                                                                                          
                }                                                                                                                                                                   
            } else {                                                                                                                                                                
                // 헛종 페널티                                                                                                                                                      
                int ev = apply_penalty(id);                                                                                                                                         
                broadcast_state(ev ? ev : EVT_RING_FAIL, id);                                                                                                                       
            }                                                                                                                                                                       
        }                                                                                                                                                                           
        else if (req.action == ACT_FOUL) {                                                                                                                                          
            time_t now = time(NULL);      // 유저공간 ktimer                                                                                                                                          
                                                                                                                                                                                        
            // 예외 1: 지금 종 쳐야 하는 상황(합 5)이면 손 뻗는 건 정상 -> 무시                                                                                                     
            // 예외 2: 2~3초 쿨다운 -> 손 계속 대고 있어도 카드가 순식간에 다 날아가지 않게 방어                                                                                    
            if (!is_bell_valid() && (now - g_state.last_foul_time[id] >= 3)) {                                                                                                      
                g_state.last_foul_time[id] = now;                                                                                                                                   
                int ev = apply_penalty(id);                                                                                                                                         
                broadcast_state(ev ? ev : EVT_FOUL_PENALTY, id);                                                                                                                    
            }                                                                                                                                                                       
        }                                                                                                                                                                           
                                                                                                                                                                                        
        // 게임이 종료되었으면 상대 스레드가 recv()에서 영원히 대기하지 않게 깨움                                                                                                   
        if (!g_state.running) {                                                                                                                                                     
            shutdown(g_socks[other], SHUT_RDWR);                                                                                                                                    
            pthread_mutex_unlock(&g_mutex);                                                                                                                                         
            break;                                                                                                                                                                  
            }                                                                                                                                                                           
                                                                                                                                                                                        
        pthread_mutex_unlock(&g_mutex);                                                                                                                                             
    }                                                                                                                                                                               
                                                                                                                                                                                        
    return NULL;                                                                                                                                                                    
}

void game_play(SOCKET *client_sock_list)
{
    pthread_t t_id[MAX_CLIENTS];
    for (int i = 0; i < MAX_CLIENTS; i++){
        g_socks[i] = client_sock_list[i];
    }

    init_game();

    broadcast_state(EVT_GAME_START, -1);

    struct thread_arg args[MAX_CLIENTS] = {{0, g_socks[0]}, {1, g_socks[1]}};

    for(int i = 0; i < MAX_CLIENTS; i++){
        pthread_create(&t_id[i], NULL, client_thread, &args[i]);
    }

    pthread_join(t_id[0], NULL);
    pthread_join(t_id[1], NULL);
}