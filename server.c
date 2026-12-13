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
#include <poll.h>
#include <sys/epoll.h>
#include <netdb.h>
#include <sys/types.h>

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
#define MAX_CARDS 56
#define MAX_FRUITS 4

static struct cards{
    unsigned int fruit;
    unsigned int num;
};

#define SERVERPORT 9000
#define BUFSIZE 512
#define MAX_CLIENT_NUM 2

pthread_mutex_t mutex;
unsigned int client_cnt = 0;

pid_t pid;

int main(int argc, char *argv[])
{
    pid_t pid_temp;
    pthread_t t_id[MAX_CLIENT_NUM];
    pid = getpid();
    pthread_mutex_init(&mutex, NULL);
    SOCKET client_sock_list[2]; 

    SOCKET listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if(listen_sock == INVALID_SOCKET) err_quit("socket() error");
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
    char buf[BUFSIZE + 1];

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
        
        if(client_cnt == MAX_CLIENT_NUM){
            pid_temp = fork(); 

            if(pid_temp == -1) {
		        printf("[%d] error: %s (%d)\n", pid, strerror(errno), __LINE__);
		        return EXIT_FAILURE;
	        }
	        else if(pid_temp == 0) {
		        int ret;
		        pid = getpid();
                printf("[%d] Game Start\n", pid);
		        game_play(client_sock_list);
		        // close(client_sock_list[0]);
                // close(client_sock_list[1]);
                // exit(EXIT_SUCCESS);
		        return EXIT_FAILURE;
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
    return EXIT_SUCCESS;
}

struct gameinit{
    int running;
    int client_turn;
    int client_deck_list[2];
    int table_pile[2];
    struct cards top[2];
    int result_code;
} gamestatus;

struct cards deck[MAX_CARDS] = {
    {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 2}, {0, 2}, {0, 2}, {0, 3}, {0, 3}, {0, 3}, {0, 4}, {0, 4}, {0, 5},
    {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 2}, {1, 2}, {1, 2}, {1, 3}, {1, 3}, {1, 3}, {1, 4}, {1, 4}, {1, 5},
    {2, 1}, {2, 1}, {2, 1}, {2, 1}, {2, 1}, {2, 2}, {2, 2}, {2, 2}, {2, 3}, {2, 3}, {2, 3}, {2, 4}, {2, 4}, {2, 5},
    {3, 1}, {3, 1}, {3, 1}, {3, 1}, {3, 1}, {3, 2}, {3, 2}, {3, 2}, {3, 3}, {3, 3}, {3, 3}, {3, 4}, {3, 4}, {3, 5}
}
int client_deck[MAX_CLIENT_NUM][MAX_CARDS/2] = {0};

void* server(void* arg)
{
    int client_sock = *((int*)arg);
    int ret;
    int switch_value;
    int ring = 0;

    send(client_sock, &gamestatus, sizeof(gamestatus), 0);

    while(gamestatus.running != 0){
        if(recv(client_sock, &switch_value, sizeof(switch_value), 0) == SOCKET_ERROR){
            err_display("recv() error"); pthread_exit();
        }
        if(switch_value == 1){
            if((gamestatus.top[0].fruit == gamestatus.top[1].fruit) && (gamestatus.top[0].num + gamestatus.top[1].num == 5)){
                if(ring == 0){
                    pthread_mutex_lock(&mutex);
                    ring = 1;
                    pthread_mutex_unlock(&mutex);

                }
                else{
                    
                }
            }
        }
    }
    
}

void game_play(SOCKET *client_sock_list)
{
    srand((unsigned int)time(NULL));
    for(int i = 0; i < MAX_CLIENT_NUM; i++){
        for (int j = 0; j < MAX_CARDS; j++){
            client_deck[i][j] = j;
        }
    }
    for(int i = 0; i < MAX_CLIENT_NUM; i++){
        for (int j = MAX_CARDS - 1; j > 0; i--) {
            int k = rand() % (j + 1); 
            int temp = client_deck[i][j];
            client_deck[i][j] = client_deck[i][k];
            client_deck[i][k] = temp;
        }
    }

    gamestatus = {1, 0, {MAX_CARDS/2, MAX_CARDS/2}, {0, 0}, {client_deck[0][0], client_deck[1][0]}};

    for(int i = 0; i < MAX_CLIENT_NUM; i++){
        pthread_create(&t_id[i], NULL, server, (void*)&client_sock_list[i]);
    }
    for(int i = 0; i < MAX_CLIENT_NUM; i++){
        pthread_join(t_id[i]);
    }
}