all: sender receiver

sender: sender.c nob.h
	gcc -Wall -Wextra -o sender sender.c

receiver: receiver.c nob.h
	gcc -Wall -Wextra -o receiver receiver.c