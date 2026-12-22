#include <arpa/inet.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define GENERATOR_STEVILK_NO_MAIN       # nastavimo zastavico, da se pri vključitvi ne definira main
#include "generator_stevilk.c"

void error(const char *msg) {
    perror(msg);
    exit(EXIT_FAILURE);
}

static int format_serial(char serial[46], uint32_t sequence, const unsigned char uuid[16]) {
    char uuid_text[37];
    int result;

    result = snprintf(uuid_text, sizeof uuid_text,
                      "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-"
                      "%02x%02x%02x%02x%02x%02x",
                      uuid[0], uuid[1], uuid[2], uuid[3],
                      uuid[4], uuid[5], uuid[6], uuid[7],
                      uuid[8], uuid[9], uuid[10], uuid[11],
                      uuid[12], uuid[13], uuid[14], uuid[15]);
    if (result < 0 || (size_t)result >= sizeof uuid_text) {
        return 0;
    }

    if (sequence > 99999999U) {
        return 0;
    }

    result = snprintf(serial, 46, "%08" PRIu32 "-%s", sequence, uuid_text);
    return result >= 0 && (size_t)result < 46;
}

static int parse_ack(const char *message, size_t length, uint32_t *crc) {
    static const char prefix[] = "PREJETO ";
    uint32_t value = 0;

    if (length != 16 || strncmp(message, prefix, sizeof prefix - 1) != 0) {
        return 0;
    }

    for (size_t i = sizeof prefix - 1; i < length; i++) {
        unsigned int digit;

        if (message[i] >= '0' && message[i] <= '9') {
            digit = (unsigned int)(message[i] - '0');
        } else if (message[i] >= 'A' && message[i] <= 'F') {
            digit = (unsigned int)(message[i] - 'A') + 10U;
        } else if (message[i] >= 'a' && message[i] <= 'f') {
            digit = (unsigned int)(message[i] - 'a') + 10U;
        } else {
            return 0;
        }
        value = (value << 4) | digit;
    }

    *crc = value;
    return 1;
}

int main(void) {
    int sock;
    ssize_t n;
    uint32_t sequence = 1;
    struct sockaddr_in server;
    struct sockaddr_in from;
    socklen_t fromlen;
    char buf[1024];
    FILE *random_source;

    random_source = fopen("/dev/urandom", "rb");
    if (random_source == NULL) {
        error("Opening /dev/urandom");
    }

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        fclose(random_source);
        error("Opening socket");
    }

    memset(&server, 0, sizeof server);
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = INADDR_ANY;
    server.sin_port = htons(5069);

    if (bind(sock, (struct sockaddr *)&server, sizeof server) < 0) {
        fclose(random_source);
        close(sock);
        error("binding");
    }

    fromlen = sizeof from;
    while (1) {
        unsigned char uuid[16];
        char serial[46];
        char response[64];
        uint32_t received_crc;

        memset(&from, 0, sizeof from);
        n = recvfrom(sock, buf, sizeof buf - 1, 0, (struct sockaddr *)&from, &fromlen);
        if (n < 0) {
            fclose(random_source);
            close(sock);
            error("recvfrom");
        }
        buf[n] = '\0';

        if (strcmp(buf, "GET") == 0) {
            uint32_t serial_crc;

            if (!generate_uuid(random_source, uuid) || !format_serial(serial, sequence, uuid)) {
                fclose(random_source);
                close(sock);
                fprintf(stderr, "Napaka pri ustvarjanju serijske številke.\n");
                return EXIT_FAILURE;
            }

            serial_crc = crc32((const unsigned char *)serial, strlen(serial));
            snprintf(response, sizeof response, "%s %08" PRIx32, serial, serial_crc);
            n = sendto(sock, response, strlen(response), 0, (struct sockaddr *)&from, fromlen);

        } else if (parse_ack(buf, (size_t)n, &received_crc)) {
            const char ack_text[] = "PREJETO";

            if (received_crc == crc32((const unsigned char *)ack_text, strlen(ack_text))) {
                sequence = sequence == 99999999U ? 1U : sequence + 1U;
                strcpy(response, "PREJETO");
            } else {
                strcpy(response, "NAPAKA 4900B4DB");
            }
            n = sendto(sock, response, strlen(response), 0, (struct sockaddr *)&from, fromlen);
        } else {
            strcpy(response, "NEPREPOZNAVEN UKAZ");
            n = sendto(sock, response, strlen(response), 0, (struct sockaddr *)&from, fromlen);
        }

        if (n < 0) {
            fclose(random_source);
            close(sock);
            error("sendto");
        }
    }

    fclose(random_source);
    close(sock);
    return EXIT_SUCCESS;
}