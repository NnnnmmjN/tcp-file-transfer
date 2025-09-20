#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <ifaddrs.h>

#define NOB_IMPLEMENTATION
#include "nob.h"



#define FLAG_FILE "f"
#define FLAG_FILE_FULL "file"
#define FLAG_FILE_ARG "FILE"
#define FLAG_SENDER "a"
#define FLAG_SENDER_FULL "address"
#define FLAG_SENDER_ARG "ADDRESS"
#define FLAG_PORT "p"
#define FLAG_PORT_FULL "port"
#define FLAG_PORT_ARG "PORT"

#define FLAG_IP_FULL "ip"

#define DEFAULT_ADDRESS "127.0.0.1"
#define DEFAULT_PORT 6000

void usage() {
	nob_log(NOB_NONE, "Usage:\n"
					  "    receiver -" FLAG_FILE " " FLAG_FILE_ARG " [-" FLAG_SENDER " " FLAG_SENDER_ARG "]");
	nob_log(NOB_NONE, "    receiver --" FLAG_IP_FULL);
	nob_log(NOB_NONE, "");
	nob_log(NOB_NONE, "Flags:\n"
					  "    -" FLAG_FILE ", --" FLAG_FILE_FULL " - path to destination " FLAG_FILE_ARG "\n"
					  "    -" FLAG_SENDER ", --" FLAG_SENDER_FULL " - IPv4 " FLAG_SENDER_ARG " of sender (default: " DEFAULT_ADDRESS ")\n"
					  "    -" FLAG_PORT ", --" FLAG_PORT_FULL " - " FLAG_PORT_ARG " of sender (default: %d)"
	, DEFAULT_PORT);
	nob_log(NOB_NONE, "");
	nob_log(NOB_NONE, "    --" FLAG_IP_FULL " - get available IPv4 addresses of this machine and return");
}

#define CHECK_FLAG(flag, flag_short, flag_long) \
	(((flag)[1] == (flag_short)[0]) || \
	 ((flag)[1] == '-' && !strcmp((flag) + 2, (flag_long))))
#define CHECK_ARG(flag, arg) if (argc <= 0) nob_return_defer_msg(1, usage(), "Missing argument `%s` for flag `%s`\n", arg, flag);



int main(int argc, char *argv[]) {
	int result = 0;
	nob_shift_args(&argc, &argv);



#define defer arg_defer
#undef nob_return_defer_msg
#define nob_return_defer_msg(value, after, fmt, ...) do { result = (value); nob_log(NOB_ERROR, fmt, ##__VA_ARGS__); after; goto defer; } while (0)

	const char *file_path = NULL;
	const char *address = DEFAULT_ADDRESS;
	int port = DEFAULT_PORT;

	const char *flag = NULL;
	while (argc > 0) {
		flag = nob_shift_args(&argc, &argv);

		if (flag[0] != '-') nob_return_defer_msg(1, usage(), "Invalid syntax: prefix flag with a `-`\n");


		if CHECK_FLAG(flag, FLAG_FILE, FLAG_FILE_FULL) {
			CHECK_ARG(flag, FLAG_FILE_ARG);
			file_path = nob_shift_args(&argc, &argv);

		} else if CHECK_FLAG(flag, FLAG_SENDER, FLAG_SENDER_FULL) {
			CHECK_ARG(flag, FLAG_SENDER_ARG);
			address = nob_shift_args(&argc, &argv);

		} else if CHECK_FLAG(flag, FLAG_PORT, FLAG_PORT_FULL) {
			CHECK_ARG(flag, FLAG_PORT_ARG);
			port = atol(nob_shift_args(&argc, &argv));

		} else if CHECK_FLAG(flag, "", FLAG_IP_FULL) {
			struct ifaddrs *ifap;
			if (getifaddrs(&ifap) < 0) nob_return_defer_msg(errno,, "Failed to obtain IP addresses of the host machine: %s", NOB_GET_ERRNO);

			size_t i = 0UL;
			for (struct ifaddrs *it = ifap; it; it = it->ifa_next) {
				if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET || !it->ifa_netmask) continue;

				struct sockaddr_in *sa = (struct sockaddr_in *) it->ifa_addr;
				address = inet_ntoa(sa->sin_addr);

				sa = (struct sockaddr_in *) it->ifa_netmask;
				int mask = __builtin_popcount(*(uint32_t *) &sa->sin_addr);

				printf("%zu. %s: %s/%d\n", i, it->ifa_name, address, mask);
				i++;
			}

			freeifaddrs(ifap);
			nob_return_defer(0);

		} else nob_return_defer_msg(1, usage(), "Unknown flag `%s`\n", flag + 1);

		continue;
defer:
		return result;
	}

	if (!file_path) nob_return_defer_msg(1, usage(), "Missing destination " FLAG_FILE_ARG "\n");
#undef defer



	Nob_StringBuilder sb = {0};
	int sock = -1;

	sock = socket(AF_INET, SOCK_STREAM, 0);
	if (sock < 0) nob_return_defer_msg(errno,, "Failed to create a socket: %s", NOB_GET_ERRNO);

	struct sockaddr_in local;
	local.sin_family = AF_INET;
	inet_pton(AF_INET, address, &local.sin_addr);
	local.sin_port = ntohs(port);

	if (bind(sock, (struct sockaddr *) &local, sizeof(local)) < 0)nob_return_defer_msg(errno,, "Failed to bind to a socket: %s", NOB_GET_ERRNO);
	listen(sock, 128);

	int client = accept(sock, NULL, NULL);

	char buffer[4096];
	int bytes_read = 0, res;
	while (1) {
		res = read(client, buffer, sizeof(buffer));
		if (res < 0) nob_return_defer_msg(errno,, "Failed to drain the buffer: %s", NOB_GET_ERRNO);
		else if (!res) break;

		bytes_read += res;
		nob_sb_append_buf(&sb, buffer, res);
	}

	if (!nob_write_entire_file(file_path, sb.items, sb.count)) nob_return_defer_msg(errno,, "Failed to write to file `%s`: %s", file_path, NOB_GET_ERRNO);
	nob_log(NOB_INFO, "Received file `%s` (%zu bytes) from %s:%d", file_path, bytes_read, address, port);

defer:
	close(sock);
	nob_sb_free(&sb);
	return result;
}