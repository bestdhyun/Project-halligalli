#if 1
#include <sys/types.h> // basic type definitions
#include <sys/socket.h> // socket(), AF_INET, ...
#include <arpa/inet.h> // htons(), htonl(), ...
#include <netdb.h> // gethostbyname(), ...
#include <unistd.h> // close(), ...
#include <fcntl.h> // fcntl(), ...
#include <pthread.h> // pthread_create(), ...
#include <stdio.h> // printf(), ...
#include <stdlib.h> // exit(), ...
#include <string.h> // strerror(), ...
#include <errno.h> // errno
#include <signal.h> //signal
#include <sys/ioctl.h> 

#include "protocol.h"
#include "my_ioctl.h"

#define DEV_PDEV    "/dev/my_pdev"    // Major 120, Minor 0
#define DEV_HCSR04  "/dev/my_hcsr04"  // Major 120, Minor 4
#define DEV_BUZZER  "/dev/my_buzzer"  // Major 120, Minor 8

static int fd_pdev = -1;
static int fd_hcsr04 = -1;
static int fd_buzzer = -1;

typedef void (*sighandler_t)(int);
static volatile sig_atomic_t running = 1;
pid_t pid;
pthread_mutex_t send_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t buzzer_mutex = PTHREAD_MUTEX_INITIALIZER;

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

char *SERVERIP = (char *)"10.10.16.105";
#define SERVERPORT 9000
#define BUFSIZE 512
#define NAME_SIZE 40
#define BANANA ')'
#define PLUM  '%'
#define LIME  'o'
#define STRAWBERRY '*'

char name[NAME_SIZE]="[DEFAULT]";
SOCKET sock = INVALID_SOCKET;

struct game_packet recv_pkt;
int player_id;

void sigint_handler(int signal);

struct client_packet send_pkt;

void print_top_cards()
{
	char fruits[4] = {BANANA, PLUM, LIME, STRAWBERRY};
	printf("=======================================================================\n");
	printf("Opponent Opening card\n");
	if(recv_pkt.top[1-player_id].num == 1){
		printf("\n\n");
		printf("    %c    \t%d remaining\n", fruits[recv_pkt.top[1-player_id].fruit], recv_pkt.deck_cnt[1-player_id]);
		printf("\n\n");
				
	}
	else if(recv_pkt.top[1-player_id].num == 2){
		printf("\n%c        \n", fruits[recv_pkt.top[1-player_id].fruit]);
		printf("          \t%d remaining\n", recv_pkt.deck_cnt[1-player_id]);
		printf("        %c\n\n", fruits[recv_pkt.top[1-player_id].fruit]);
	
	}
	else if(recv_pkt.top[1-player_id].num == 3){
		printf("\n%c        \n", fruits[recv_pkt.top[1-player_id].fruit]);
		printf("    %c      \t%d remaining\n", fruits[recv_pkt.top[1-player_id].fruit], recv_pkt.deck_cnt[1-player_id]);
		printf("        %c\n\n", fruits[recv_pkt.top[1-player_id].fruit]);
			
	}
	else if(recv_pkt.top[1-player_id].num == 4){
		printf("\n%c        %c\n", fruits[recv_pkt.top[1-player_id].fruit], fruits[recv_pkt.top[1-player_id].fruit]);
		printf("          \t%d remaining\n", recv_pkt.deck_cnt[1-player_id]);
		printf("%c        %c\n\n", fruits[recv_pkt.top[1-player_id].fruit], fruits[recv_pkt.top[1-player_id].fruit]);
				
	}
	else if(recv_pkt.top[1-player_id].num == 5){
		printf("\n%c        %c\n", fruits[recv_pkt.top[1-player_id].fruit], fruits[recv_pkt.top[1-player_id].fruit]);
		printf("    %c      \t%d remaining\n", fruits[recv_pkt.top[1-player_id].fruit], recv_pkt.deck_cnt[1-player_id]);
		printf("%c        %c\n\n", fruits[recv_pkt.top[1-player_id].fruit], fruits[recv_pkt.top[1-player_id].fruit]);
				
	}
	else{
		for(int i = 0; i < 5; i++){
			if(i == 2){
				printf("\t%dremaining", recv_pkt.deck_cnt[1-player_id]);
			}
			printf("\n");
		}
	}

	printf("-----------------------------------------------------------------------\n");
	printf("Your opening card\n");
	if(recv_pkt.top[player_id].num == 1){
		printf("\n\n");
		printf("    %c    \t%d remaining\n", fruits[recv_pkt.top[player_id].fruit], recv_pkt.deck_cnt[player_id]);
		printf("\n\n");
				
	}
	else if(recv_pkt.top[player_id].num == 2){
		printf("\n%c        \n", fruits[recv_pkt.top[player_id].fruit]);
		printf("          \t%d remaining\n", recv_pkt.deck_cnt[player_id]);
		printf("        %c\n\n", fruits[recv_pkt.top[player_id].fruit]);
	
	}
	else if(recv_pkt.top[player_id].num == 3){
		printf("\n%c        \n", fruits[recv_pkt.top[player_id].fruit]);
		printf("    %c      \t%d remaining\n", fruits[recv_pkt.top[player_id].fruit], recv_pkt.deck_cnt[player_id]);
		printf("        %c\n\n", fruits[recv_pkt.top[player_id].fruit]);
			
	}
	else if(recv_pkt.top[player_id].num == 4){
		printf("\n%c        %c\n", fruits[recv_pkt.top[player_id].fruit], fruits[recv_pkt.top[player_id].fruit]);
		printf("          \t%d remaining\n", recv_pkt.deck_cnt[player_id]);
		printf("%c        %c\n\n", fruits[recv_pkt.top[player_id].fruit], fruits[recv_pkt.top[player_id].fruit]);
				
	}
	else if(recv_pkt.top[player_id].num == 5){
		printf("\n%c        %c\n", fruits[recv_pkt.top[player_id].fruit], fruits[recv_pkt.top[player_id].fruit]);
		printf("    %c      \t%d remaining\n", fruits[recv_pkt.top[player_id].fruit], recv_pkt.deck_cnt[player_id]);
		printf("%c        %c\n\n", fruits[recv_pkt.top[player_id].fruit], fruits[recv_pkt.top[player_id].fruit]);
				
	}
	else{
		for(int i = 0; i < 5; i++){
			if(i == 2){
				printf("\t%dremaining", recv_pkt.deck_cnt[player_id]);
			}
			printf("\n");
		}
	}
	printf("=======================================================================\n");
}

void *ring_thread(void *arg)
{
	SOCKET sock = *(SOCKET *)arg;

	while(recv_pkt.running){
		if(recv_pkt.event_code == EVT_GAME_OVER){
			pthread_exit(NULL);
		}
		if (ioctl(fd_pdev, MY_IOCTL_CMD_KEY_RING, 0) < 0) {
			if (errno == EINTR) break;
			perror("ioctl KEY_RING");
			break;
		}

		pthread_mutex_lock(&send_mutex);
		send_pkt.action = ACT_RING;
		send_pkt.round_id = recv_pkt.round_id;
		send(sock, &send_pkt, sizeof(send_pkt), 0);
		pthread_mutex_unlock(&send_mutex);
	}
	return NULL;
}

void *reverse_thread(void *arg)
{
	SOCKET sock = *(SOCKET *)arg;

	while(recv_pkt.running){
		if(recv_pkt.event_code == EVT_GAME_OVER){
			pthread_exit(NULL);
		}
		if(recv_pkt.current_turn == player_id){
			if (ioctl(fd_pdev, MY_IOCTL_CMD_IRQ2_EN, 0) < 0) {
				if (errno == EINTR) break;
				perror("ioctl KEY_REVERSE");
				break;
			}

			if (ioctl(fd_pdev, MY_IOCTL_CMD_KEY_REVERSE, 0) < 0) {
				if (errno == EINTR) break;
				perror("ioctl KEY_REVERSE");
				break;
			}

			pthread_mutex_lock(&send_mutex);
			send_pkt.action = ACT_FLIP;
			send_pkt.round_id = recv_pkt.round_id;
			send(sock, &send_pkt, sizeof(send_pkt), 0);
			pthread_mutex_unlock(&send_mutex);

			if (ioctl(fd_pdev, MY_IOCTL_CMD_IRQ2_DIS, 0) < 0) {
				if (errno == EINTR) break;
				perror("ioctl KEY_REVERSE");
				break;
			}
		} else {
			usleep(50000);
		}
	}
	return NULL;
}

void *hcsr04_thread(void *arg)
{
	SOCKET sock = *(SOCKET *)arg;
	unsigned int echo_us = 0;
    double dist_cm = 0.0;
	int warn_freq = 1000;
    int is_warning = 0;
	int packet_send = 0;
	unsigned int sleep_count = 0;
	
	while(recv_pkt.running){
		if(recv_pkt.event_code == EVT_GAME_OVER){
			pthread_exit(NULL);
		}
		if (ioctl(fd_hcsr04, MY_IOCTL_CMD_GET_DIST, &echo_us) < 0) {
            perror("ioctl GET_DIST");
        } else {
            dist_cm = echo_us / 58.0;

            /* 5cm 이내 접근 시 부저 경고음 + 반칙 패킷 전송 */
            if (dist_cm > 0.0 && dist_cm < 5.0) {
				sleep_count++;
                if (!is_warning) {
					pthread_mutex_lock(&buzzer_mutex);
                    ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_ON, &warn_freq);
					pthread_mutex_unlock(&buzzer_mutex);
                    is_warning = 1;
                }
				if(!packet_send){
					pthread_mutex_lock(&send_mutex);
					send_pkt.action = ACT_FOUL;
					send_pkt.round_id = recv_pkt.round_id;
					send(sock, &send_pkt, sizeof(send_pkt), 0);
					pthread_mutex_unlock(&send_mutex);
					packet_send = 1;
					sleep_count = 0;
				}
            } else {
                if (is_warning) {
					pthread_mutex_lock(&buzzer_mutex);
                    ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_OFF, 0);
					pthread_mutex_unlock(&buzzer_mutex);
                    is_warning = 0;
                }
				packet_send = 0;
				sleep_count = 0;
            }
        }
        usleep(500000); // 500ms 대기
		if(sleep_count >= 10) {
			packet_send = 0;
			sleep_count = 0;
		}
	}
	return NULL;
}

void *broadcast_thread(void *arg)
{
	SOCKET sock = *(SOCKET *)arg;
	int warn_freq = 500;
	int success_freq = 2000;
	while(recv_pkt.running)
	{
		ssize_t r = recv(sock, &recv_pkt, sizeof(recv_pkt), 0);
		if (r <= 0) {
			printf("Server disconnected.\n");
			recv_pkt.running = 0;
			break;
		}
		//터미널에 gui 형태로 패킷 내용을 실제 게임처럼 구현
		switch(recv_pkt.event_code)
		{
			case EVT_FLIPPED:
				if(player_id == recv_pkt.event_player){
					printf("Flipped\n");
				}
				else{
					printf("Opponent Flipped\n");
				}
				break;

			case EVT_RING_SUCCESS:
				if(player_id == recv_pkt.event_player){
					printf("Ring bell Success\n");
					pthread_mutex_lock(&buzzer_mutex);
					ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_ON, &success_freq);
					usleep(500000);
					ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_OFF, 0);
					pthread_mutex_unlock(&buzzer_mutex);
				}
				else{
					printf("Opponent Ring bell Success\n");
				}
				break;
				
			case EVT_RING_FAIL:
				if(player_id == recv_pkt.event_player){
					printf("Ring bell Failed\n");
					pthread_mutex_lock(&buzzer_mutex);
					ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_ON, &warn_freq);
					usleep(100000);
					ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_OFF, 0);
					usleep(100000);
					ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_ON, &warn_freq);
					usleep(300000);
					ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_OFF, 0);
					pthread_mutex_unlock(&buzzer_mutex);
				}
				else{
					printf("Opponent Ring bell Failed\n");
				}
				break;

			case EVT_FOUL_PENALTY:
				if(player_id == recv_pkt.event_player){
					printf("You got a penalty\n");
				}
				else{
					printf("Opponent got a penalty\n");
				}
				break;

			case EVT_GAME_OVER:
				printf("Game Over\n");
				return NULL;

			case EVT_OPPONENT_LEFT:
				printf("Opponent left the game.\n");
				return NULL;
		}

		print_top_cards();
		
		/* 현재 턴 기준으로 LED 동기화 */
		if (recv_pkt.running) {
			if (recv_pkt.current_turn == player_id) {
				ioctl(fd_pdev, MY_IOCTL_CMD_LED_ON, 0);
				printf("Your Turn\n");
			} else {
				ioctl(fd_pdev, MY_IOCTL_CMD_LED_OFF, 0);
			}
		}
	}
	return NULL;
}

int main(int argc, char *argv[])
{
	pthread_t tid_ring, tid_reverse, tid_hcsr04, tid_broadcast;
	pid = getpid();
    unsigned int echo_us = 0;
	int ret = 1, retval = 1;

	sighandler_t sig_ret;
	sig_ret = signal(SIGINT, sigint_handler);
	if(sig_ret == SIG_ERR) {
		printf("[%d] can't set signal handler\n", pid);
		return EXIT_FAILURE;
	}

	if(argc!=2) {
		printf("Usage : %s <name>\n", argv[0]);
		exit(1);
	}

	fd_pdev = open(DEV_PDEV, O_RDWR);
    fd_hcsr04 = open(DEV_HCSR04, O_RDWR);
    fd_buzzer = open(DEV_BUZZER, O_RDWR);

	 if (fd_pdev < 0 || fd_hcsr04 < 0 || fd_buzzer < 0) {
        perror("Device open failed");
        goto cleanup;
    }
	
	printf("Device Checking: press A and B once\n");
	ioctl(fd_pdev, MY_IOCTL_CMD_IRQ2_EN, 0);
	ioctl(fd_pdev, MY_IOCTL_CMD_IRQ1_EN, 0);
	ret = ioctl(fd_pdev, MY_IOCTL_CMD_KEY_RING);
	if (!ret){
		printf("A switch connected\n");
	}
	else goto cleanup;

	ret = ioctl(fd_pdev, MY_IOCTL_CMD_KEY_REVERSE);
	if (!ret){
		printf("B switch connected\n");
	}
	else goto cleanup;

	printf("Device Checking: Release hands from A switch for 5s.\n");
	sleep(5);
	ret = ioctl(fd_hcsr04, MY_IOCTL_CMD_GET_DIST, &echo_us);
	if (!ret){
		printf("hcsr04 connected\n");
	}
	else goto cleanup;
	printf("=== All Drivers Test done.(Press Ctrl+C to exit) ===\n");

	sprintf(name, "%s", argv[1]);
	sock = socket(AF_INET, SOCK_STREAM, 0);
	if(sock == INVALID_SOCKET) err_quit("socket()");
	// connect()
	struct sockaddr_in serveraddr;
	memset(&serveraddr, 0, sizeof(serveraddr));
	serveraddr.sin_family = AF_INET;
	inet_pton(AF_INET, SERVERIP, &serveraddr.sin_addr);
	serveraddr.sin_port = htons(SERVERPORT);
	retval = connect(sock, (struct sockaddr *)&serveraddr, sizeof(serveraddr));
	if(retval == SOCKET_ERROR) err_quit("Connect error"); else printf("Server Connected\n");

	printf("Waiting player...\n");

	if (recv(sock, &recv_pkt, sizeof(recv_pkt), 0) <= 0) {
		err_display("recv() error");
		goto cleanup;
	}
	printf("Game Start\n");
	player_id = recv_pkt.your_id;

	if(recv_pkt.event_code == EVT_GAME_START){
		/* 게임 시작 시 선공 플레이어 LED 켜기, 후공은 IRQ2 비활성화 */
		if (recv_pkt.current_turn == player_id) {
			ioctl(fd_pdev, MY_IOCTL_CMD_LED_ON, 0);
			printf("Your Turn\n");
		} else {
			ioctl(fd_pdev, MY_IOCTL_CMD_LED_OFF, 0);
			ioctl(fd_pdev, MY_IOCTL_CMD_IRQ2_DIS, 0);
		}

		pthread_create(&tid_ring, NULL, ring_thread, &sock);
		pthread_create(&tid_reverse, NULL, reverse_thread, &sock);
		pthread_create(&tid_hcsr04, NULL, hcsr04_thread, &sock);
		pthread_create(&tid_broadcast, NULL, broadcast_thread, &sock);
		
		pthread_join(tid_broadcast, NULL);
		pthread_cancel(tid_ring);
		pthread_cancel(tid_reverse);
		pthread_join(tid_ring, NULL);
		pthread_join(tid_reverse, NULL);
		pthread_join(tid_hcsr04, NULL);
	}

	if(player_id == recv_pkt.winner){
		printf("You Win!\n");
	}
	else if(recv_pkt.winner == -1){
		printf("Draw!\n");
	}
	else{
		printf("You Lose!\n");
	}
	

cleanup:
    if (fd_buzzer >= 0) {
        ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_OFF, 0);
        close(fd_buzzer);
    }
    if (fd_pdev >= 0) {
        ioctl(fd_pdev, MY_IOCTL_CMD_LED_OFF, 0);
        close(fd_pdev);
    }
    if (fd_hcsr04 >= 0) {
        close(fd_hcsr04);
    }
	if (sock >= 0) {
		close(sock);
	}
	ioctl(fd_pdev, MY_IOCTL_CMD_LED_OFF, 0);
	ioctl(fd_pdev, MY_IOCTL_CMD_IRQ2_EN, 0);
	ioctl(fd_pdev, MY_IOCTL_CMD_IRQ2_EN, 0);
	pthread_mutex_destroy(&send_mutex);
	pthread_mutex_destroy(&buzzer_mutex);
	return EXIT_SUCCESS;
}

void sigint_handler(int signal)
{
	(void)signal;
	running = 0;
	if (fd_buzzer >= 0) {
        ioctl(fd_buzzer, MY_IOCTL_CMD_BUZZER_OFF, 0);
        close(fd_buzzer);
    }
    if (fd_pdev >= 0) {
        ioctl(fd_pdev, MY_IOCTL_CMD_LED_OFF, 0);
        close(fd_pdev);
    }
    if (fd_hcsr04 >= 0) {
        close(fd_hcsr04);
    }
	if (sock >= 0) {
		close(sock);
	}
	_exit(EXIT_FAILURE);
}

#endif