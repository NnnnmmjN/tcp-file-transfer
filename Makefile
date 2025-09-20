all: sender receiver

sender: sender.c
	gcc -Wall -Wextra -o sender sender.c

receiver: receiver.c
	gcc -Wall -Wextra -o receiver receiver.c