#include <stdint.h>
#include "exception.h"
#include "uart.h"
#include "opl3.h"
#include "gpu.h"
#include "drv_enc28j60.h"
#include "lwip/timeouts.h"
#include "lwip/netif.h"
#include "lwip/prot/dhcp.h"      // for DHCP_STATE_x defines
#include "lwip/dhcp.h"      // for DHCP_STATE_x defines
#include <stddef.h>
#include <stdio.h>
#include "lwip/apps/tftp_client.h"
#define SCREEN_WIDTH  80
#define SCREEN_HEIGHT 60
#define FRAMEBUFFER   ((volatile unsigned char*) 0xc0800000) // Replace with your framebuffer base address
extern struct netif enc_netif;

// Cursor position
unsigned char cursor_x = 0;
unsigned char cursor_y = 0;

int atoi(const char *str) {
    int res = 0;
    int sign = 1;

    // skip whitespace
    while (*str == ' ' || *str == '\t' || *str == '\n' || *str == '\r')
        str++;

    if (*str == '-') {
        sign = -1;
        str++;
    } else if (*str == '+') {
        str++;
    }

    while (*str >= '0' && *str <= '9') {
        res = res * 10 + (*str - '0');
        str++;
    }

    return sign * res;
}



uint32_t sys_now(void) {
    static uint32_t fake_time = 0;
    return fake_time++;  // increments by 1 each call, ~1ms per call if called every ms
}


// Function to move the cursor to the start of the next line
void newline() {
    cursor_x = 5;
    cursor_y++;
    if (cursor_y >= SCREEN_HEIGHT) {
        cursor_y = SCREEN_HEIGHT - 1; // Scroll screen if at the bottom
        // You could implement scrolling by shifting framebuffer content up
    }
}

// Function to print a character to the framebuffer
void print_char(char c) {
    if (c == '\n') {
        newline();
        return;
    }

    // Write the character to the framebuffer at the current cursor position
    FRAMEBUFFER[cursor_y * SCREEN_WIDTH + cursor_x] = c;

    // Move the cursor to the next position
    cursor_x++;
    if (cursor_x >= SCREEN_WIDTH) {
        cursor_x = 0;
        cursor_y++;
        if (cursor_y >= SCREEN_HEIGHT) {
            cursor_y = SCREEN_HEIGHT - 1; // Scroll screen if at the bottom
        }
    }
}


volatile uint64_t counter;
void delayLoop(){
    counter = 300000;
    while(counter>0){
        counter--;
    }
}


void printIp(uint32_t ip) {
    uint8_t* bytes = (uint8_t*)&ip;
    printf("%u.%u.%u.%u\n", bytes[0], bytes[1], bytes[2], bytes[3]);
}
void lwip_setup(void);
void enc28j60_rx_poll(struct netif* netif);

void console_init(void);
// Example usage
void main() {
    delayLoop();
    initGPU();
        setbuf(stdout, NULL);
    printf("Hello, World!\n");
    printf("This is a test of the print routine.\n");
    printf("Another line here!\n");

    printf("This is actually coming from printf!! %02X",0xaa);
    initializeGenericHandling();
    detectUart();
    detectOpl();
    //enableLed();
    uint8_t mac[] = {0xb8,0x27,0xeb,0x56,0x8f,0x66};
    enc28j60Init(mac);
    uint8_t random_packet[] = {
    // Ethernet header (14 bytes)
    0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE,  // Destination MAC
    0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC,  // Source MAC
    0x08, 0x00,                          // EtherType: IPv4 (0x0800)

    // IPv4 header (20 bytes)
    0x45, 0x00, 0x00, 0x1C,              // Version, IHL, TOS, Total Length = 28
    0x00, 0x01, 0x00, 0x00,              // ID, Flags, Fragment offset
    0x40, 0x11, 0x72, 0xB7,              // TTL=64, Protocol=UDP (17), Checksum
    0xC0, 0xA8, 0x01, 0x01,              // Source IP: 192.168.1.1
    0xC0, 0xA8, 0x01, 0x02,              // Dest IP:   192.168.1.2

    // UDP header (8 bytes)
    0x1F, 0x90, 0x00, 0x35,              // Src Port=8080, Dst Port=53 (DNS)
    0x00, 0x08, 0x00, 0x00,              // Length=8, Checksum=0

    // Payload (0 bytes – just headers in this case)
};
    enc28j60PacketSend(42,random_packet);
    enc28j60PacketSend(42,random_packet);
    lwip_setup();
    enc28j60PacketSend(42,random_packet);
    for (int i = 0; i < 10000; i++) {
    sys_check_timeouts();
}
    dhcp_start(&enc_netif);
    //enc28j60PacketSend(42,random_packet);

    int last_dhcp_state = -1;
while (1) {
    sys_check_timeouts();
    enc28j60_rx_poll(&enc_netif);

    struct dhcp* dhcp = netif_dhcp_data(&enc_netif);
    int state = dhcp ? dhcp->state : -1;

    if (state != last_dhcp_state) {
        last_dhcp_state = state;

        if (dhcp) {
            switch (state) {
                case DHCP_STATE_BOUND:
                    printf("DHCP: IP acquired: ");
                    printIp(enc_netif.ip_addr.addr);
                    console_init();
                    
                    break;
                case DHCP_STATE_REQUESTING:
                    printf("DHCP: Requesting...\n");
                    break;
                case DHCP_STATE_SELECTING:
                    printf("DHCP: Selecting...\n");
                    break;
                case DHCP_STATE_RENEWING:
                    printf("DHCP: Renewing lease...\n");
                    break;
                
            }
        } else {
            printf("DHCP: Not started\n");
        }
    }

    // Sleep 10ms or keep your nop delay if sys_msleep not available
}
}
