#include <stdio.h>  // VI operacije (printf, scanf)
#include <stdint.h>  // Tipi podatkov
#include <inttypes.h>  // Omogoči uporabo PRIx32, ki je formatni zapis za izpis 32-bitnega števila v šestnajstiški obliki.
#include <string.h>  // Funkcije za delo z nizi

// Funkcija za izračun CRC32 (Cyclic Redundancy Check) za preverjanje integritete podatkov.
// Sprejme podatke (data) in njihovo dolžino (length) ter vrne izračunano CRC32 vrednost.
uint32_t crc32(const unsigned char *data, size_t length) {
    uint32_t crc = UINT32_MAX;
    // size_t is an unsigned integer type that represents the size of objects in bytes
    for (size_t i = 0; i < length; i++) {
        // XOR operacija med trenutnim CRC in podatkom
        crc ^= data[i];     
        for (unsigned int bit = 0; bit < 8; bit++) {
            // Desno premikanje CRC za 1 bit in uporaba polinoma 0xEDB88320, če je najmanjši bit enak 1
            crc = (crc >> 1) ^ ((crc & 1U) ? UINT32_C(0xEDB88320) : 0U);    
        }
    }
    // vrne invertiran CRC, da se zagotovi pravilna vrednost
    return crc ^ UINT32_MAX;
}

// Prebere 16 naključnih bajtov in nastavi UUID različico 4 ter varianto.
int generate_uuid(FILE *random_source, unsigned char uuid[16]) {
    if (fread(uuid, 1, 16, random_source) != 16) {
        return 0;
    }
    // V šestem bajtu nastavi bite, ki označujejo UUID različice 4. 
    // Maska 0x0f ohrani spodnje štiri bite, 0x40 pa nastavi zgornje bite na različico 4.
    uuid[6] = (unsigned char)((uuid[6] & 0x0fU) | 0x40U);
    // V osmem bajtu nastavi bite UUID-jeve variante. 
    // Maska 0x3f ohrani spodnjih šest bitov, 0x80 pa nastavi zahtevano varianto.
    uuid[8] = (unsigned char)((uuid[8] & 0x3fU) | 0x80U);
    return 1;
}

#ifndef GENERATOR_STEVILK_NO_MAIN
int main(void) {
    // Odpri /dev/urandom za branje naključnih podatkov
    FILE *random_source = fopen("/dev/urandom", "rb");      // rb -> read binary mode     
    if (random_source == NULL) {
        printf("Ne morem odpreti /dev/urandom!");
        return 1;
    }
    for (int i = 1; i <= 100; i++) {
        unsigned char uuid[16];     // 16 oktetov za 128-bitni UUID
        char uuid_str[37];      // 36 znakov + 1 za null terminator
        char serial[46];    // 8 znakov za sekvenco + 1 za '-' + 36 znakov za UUID + 1 za null terminator

        if (!generate_uuid(random_source, uuid)) {
            printf("Napaka pri branju nakljucnih podatkov.\n");
            fclose(random_source);
            return 1;
        }
        
        // Formatiranje UUID v standardni zapis z vezaji: 8-4-4-4-12
        // %02x -> format za izpis dveh števk v šestnajstiški obliki
        snprintf(uuid_str, sizeof uuid_str,
                 "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-"
                 "%02x%02x%02x%02x%02x%02x",
                 uuid[0], uuid[1], uuid[2], uuid[3],
                 uuid[4], uuid[5], uuid[6], uuid[7],
                 uuid[8], uuid[9], uuid[10], uuid[11],
                 uuid[12], uuid[13], uuid[14], uuid[15]);
        
        // Formatiranje serijske številke, ki vključuje zaporedno številko in UUID
        // %08u -> format za izpis 8-mestne decimalne številke
        snprintf(serial, sizeof serial, "%08u-%s", i, uuid_str);

        printf("%s %08" PRIx32 "\n", serial, crc32((const unsigned char *)serial, strlen(serial)));
    }

    fclose(random_source);
    return 0;
}
#endif
