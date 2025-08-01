#include "lwip/tcp.h"
#include <string.h>
#include "lwip/apps/tftp_client.h"
#include <stdio.h>
#define RX_BUFFER_SIZE 512
#define OUTPUT_BUFFER_SIZE 256
extern struct netif enc_netif;
struct tcp_pcb* active_pcb = NULL;
typedef void (*cmd_func_t)(const char* args, struct tcp_pcb* tpcb);
typedef struct {
    const char* name;
    cmd_func_t func;
    const char* help;
} command_t;
static void tcp_write_str(struct tcp_pcb* tpcb, const char* str) {
    if(tpcb == NULL){
        if(active_pcb==NULL) return;
        tpcb = active_pcb;
    }
    tcp_write(tpcb, str, strlen(str), TCP_WRITE_FLAG_COPY);
    tcp_output(tpcb);
}
// Simple itoa for decimal, supports 0-9999
static void simple_itoa(int val, char* buf, int bufsize) {
    if (val == 0) {
        if (bufsize > 1) { buf[0] = '0'; buf[1] = 0; }
        return;
    }
    int pos = 0, start = 0;
    char temp[10];
    while (val > 0 && pos < (int)sizeof(temp)-1) {
        temp[pos++] = '0' + (val % 10);
        val /= 10;
    }
    if (pos >= bufsize) pos = bufsize-1;
    // reverse
    for (int i = pos-1; i >= 0 && start < bufsize-1; i--, start++) {
        buf[start] = temp[i];
    }
    buf[start] = 0;
}

// Dumb strcpy
static void simple_strcpy(char* dst, const char* src, int maxlen) {
    int i = 0;
    while (src[i] && i < maxlen-1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

void cmd_help(const char* args, struct tcp_pcb* tpcb);
void cmd_echo(const char* args, struct tcp_pcb* tpcb);
void cmd_hexdump(const char* args,  struct tcp_pcb* tpcb);
void cmd_poke(const char* args, struct tcp_pcb* tpcb);
void cmd_fill(const char* args, struct tcp_pcb* tpcb);
void cmd_tftp_load(const char* args, struct tcp_pcb* tpcb);
void cmd_jmp_addr(const char* args, struct tcp_pcb* tpcb);
command_t commands[] = {
    {"help", cmd_help, "Show this help"},
    {"echo", cmd_echo, "Echo arguments"},
    {"hexdump", cmd_hexdump, "Dump memory: hexdump <addr> [len]"},
    {"poke",cmd_poke, "Poke value into memory!"},
    {"fill",cmd_fill, "Fill memory area"},
    {"jump",cmd_jmp_addr, "Jump to addr!"},
    {"tftpget",cmd_tftp_load,"Load <file> to <addr>"},
    {NULL, NULL, NULL}
};


static int hex_to_int(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Parses hex string like "1A3F" into uint32_t, returns -1 on error
static int parse_hex(const char* str, uint32_t* out) {
    uint32_t val = 0;
    int digit;
    if (!str || !*str) return -1;
    while (*str) {
        digit = hex_to_int(*str);
        if (digit < 0) return -1;
        val = (val << 4) | digit;
        str++;
    }
    *out = val;
    return 0;
}


void cmd_poke(const char* args, struct tcp_pcb* tpcb) {
    if (!args) {
        tcp_write_str(tpcb, "Usage: poke <address> <byte>\n");
        return;
    }

    // Parse address (first token)
    const char* space = args;
    while (*space && *space != ' ') space++;

    if (*space != ' ') {
        tcp_write_str(tpcb, "Usage: poke <address> <byte>\n");
        return;
    }

    char addr_str[11] = {0};
    int addr_len = (space - args) > 10 ? 10 : (space - args);
    for (int i = 0; i < addr_len; i++) addr_str[i] = args[i];

    uint32_t addr;
    if (parse_hex(addr_str, &addr) < 0) {
        tcp_write_str(tpcb, "Invalid address\n");
        return;
    }

    // Parse byte value (second token)
    const char* byte_str = space + 1;
    uint32_t byte_val;
    if (parse_hex(byte_str, &byte_val) < 0 || byte_val > 0xFF) {
        tcp_write_str(tpcb, "Invalid byte value\n");
        return;
    }

    *((uint8_t*)(uintptr_t)addr) = (uint8_t)byte_val;
    tcp_write_str(tpcb, "Byte written\n");
}


static void* dummy_open(const char* fname, const char* mode, u8_t write) {
    tcp_write_str(NULL,"dummy open");
    return (void*)1; // dummy handle (non-NULL)
}

static void dummy_close(void* handle) {
    tcp_write_str(NULL,"tftp close\n");
}

static int dummy_read(void* handle, void* buf, int bytes) {
    tcp_write_str(NULL,"tftp read \n");
    return 0; // no data
}
uint8_t* tftp_start;
uint8_t* tftp_ptr;

static int dummy_write(void* handle, struct pbuf* p) {
    struct pbuf* q;
    for(q = p; q != NULL; q = q->next) {
        memcpy(tftp_ptr, q->payload, q->len);
        tftp_ptr += q->len;
    }
    return p->tot_len;
}

static void dummy_error(void* handle, int err, const char* msg, int size) {
    printf("tftp error \n");
}
struct tftp_context dummy_ctx = {
    .open = dummy_open,
    .close = dummy_close,
    .read = dummy_read,
    .write = dummy_write,
    .error = dummy_error,
};


void cmd_tftp_load(const char* args, struct tcp_pcb* tpcb) {
    if (!args) {
        tcp_write_str(tpcb, "Usage: tftpget <file> <address>\n");
        return;
    }

    // Extract filename
    const char* space = args;
    while (*space && *space != ' ') space++;
    if (*space != ' ') {
        tcp_write_str(tpcb, "Usage: tftpget <file> <address>\n");
        return;
    }

    char filename[64] = {0};
    int len = (space - args > 63) ? 63 : (space - args);
    for (int i = 0; i < len; i++) filename[i] = args[i];

    // Skip space and parse address
    const char* addr_str = space + 1;
    uint32_t addr;
    if (parse_hex(addr_str, &addr) < 0) {
        tcp_write_str(tpcb, "Invalid address\n");
        return;
    }
    tftp_ptr = (uint8_t*)addr;
    tftp_start = tftp_ptr;
    // At this point: `filename` contains the file name, `addr` is the destination address
    tcp_write_str(tpcb, "Starting TFTP load...\n");
    // call your TFTP code here
    tftp_init_client(&dummy_ctx);
    ip_addr_t gw = enc_netif.gw;  // default gateway IP from netif
    tftp_get(cmd_tftp_load, &gw, 69, filename, TFTP_MODE_OCTET);


}
void cmd_jmp_addr(const char* args, struct tcp_pcb* tpcb){
    if (!args) {
        tcp_write_str(tpcb, "Usage: jump <address>\n");
        return;
    }

    // Parse address
    const char* space1 = args;
    while (*space1 && *space1 != ' ') space1++;

    char addr_str[11] = {0};
    int addr_len = (space1 - args > 10) ? 10 : (space1 - args);
    for (int i = 0; i < addr_len; i++) addr_str[i] = args[i];

    uint32_t addr;
    if (parse_hex(addr_str, &addr) < 0) {
        tcp_write_str(tpcb, "Invalid address\n");
        return;
    }

    tcp_write_str(tpcb, "Jumping...\n");

    // Close socket
    tcp_close(tpcb);

    // Small delay or nop to flush output (optional)
    for (volatile int i = 0; i < 100000; i++) __asm__("nop");

    // Cast and jump
    void (*fn)(void) = (void (*)(void))((uintptr_t)addr);
    fn();
}


void cmd_fill(const char* args, struct tcp_pcb* tpcb) {
    if (!args) {
        tcp_write_str(tpcb, "Usage: fill <address> <length> <byte>\n");
        return;
    }

    // Parse address (first token)
    const char* space1 = args;
    while (*space1 && *space1 != ' ') space1++;

    if (*space1 != ' ') {
        tcp_write_str(tpcb, "Usage: fill <address> <length> <byte>\n");
        return;
    }

    char addr_str[11] = {0};
    int addr_len = (space1 - args) > 10 ? 10 : (space1 - args);
    for (int i = 0; i < addr_len; i++) addr_str[i] = args[i];

    uint32_t addr;
    if (parse_hex(addr_str, &addr) < 0) {
        tcp_write_str(tpcb, "Invalid address\n");
        return;
    }

    // Parse length (second token)
    const char* space2 = space1 + 1;
    while (*space2 && *space2 != ' ') space2++;

    if (*space2 != ' ') {
        tcp_write_str(tpcb, "Usage: fill <address> <length> <byte>\n");
        return;
    }

    char length_str[11] = {0};
    int length_len = (space2 - (space1 + 1)) > 10 ? 10 : (space2 - (space1 + 1));
    for (int i = 0; i < length_len; i++) length_str[i] = space1[1 + i];

    uint32_t length = 0;
    for (int i = 0; i < length_len; i++) {
        if (length_str[i] < '0' || length_str[i] > '9') {
            tcp_write_str(tpcb, "Invalid length\n");
            return;
        }
        length = length * 10 + (length_str[i] - '0');
    }
    if (length == 0) {
        tcp_write_str(tpcb, "Length must be > 0\n");
        return;
    }
    if (length > 1024) length = 1024; // safety cap

    // Parse byte value (third token)
    const char* byte_str = space2 + 1;
    uint32_t byte_val;
    if (parse_hex(byte_str, &byte_val) < 0 || byte_val > 0xFF) {
        tcp_write_str(tpcb, "Invalid byte value\n");
        return;
    }

    // Fill memory
    for (uint32_t i = 0; i < length; i++) {
        *((uint8_t*)(uintptr_t)(addr + i)) = (uint8_t)byte_val;
    }

    tcp_write_str(tpcb, "Memory filled\n");
}

void cmd_hexdump(const char* args, struct tcp_pcb* tpcb) {
    if (!args) {
        tcp_write_str(tpcb, "Usage: hexdump <address> [length]\n");
        return;
    }

    // Parse address (first token)
    const char* space = args;
    while (*space && *space != ' ') space++;

    char addr_str[11] = {0};
    int addr_len = (space - args) > 10 ? 10 : (space - args);
    for (int i = 0; i < addr_len; i++) addr_str[i] = args[i];

    uint32_t addr;
    if (parse_hex(addr_str, &addr) < 0) {
        tcp_write_str(tpcb, "Invalid address\n");
        return;
    }

    // Parse length (optional)
    uint32_t length = 128;
    if (*space == ' ') {
        const char* len_str = space + 1;
        length = 0;
        while (*len_str >= '0' && *len_str <= '9') {
            length = length * 10 + (*len_str - '0');
            len_str++;
        }
        if (length == 0) length = 128;
    }
    if (length > 256) length = 256;

    // Prepare line buffer
    char line[80];
    const char* hex_digits = "0123456789ABCDEF";

    for (uint32_t off = 0; off < length; off += 16) {
        int line_pos = 0;
        uint32_t line_addr = addr + off;

        for (int i = 0; i < 8; i++) {
            // extract from high nibble to low nibble
            int shift = 28 - i * 4;
            line[line_pos++] = hex_digits[(line_addr >> shift) & 0xF];
        }

        line[line_pos++] = ':';
        line[line_pos++] = ' ';

        // Hex bytes
        for (int i = 0; i < 16; i++) {
            if (off + i < length) {
                uint8_t b = *((uint8_t*)(uintptr_t)(addr + off + i));
                line[line_pos++] = hex_digits[(b >> 4) & 0xF];
                line[line_pos++] = hex_digits[b & 0xF];
                line[line_pos++] = ' ';
            } else {
                line[line_pos++] = ' ';
                line[line_pos++] = ' ';
                line[line_pos++] = ' ';
            }
        }

        line[line_pos++] = ' ';

        // ASCII
        for (int i = 0; i < 16; i++) {
            if (off + i < length) {
                char c = *((char*)(uintptr_t)(addr + off + i));
                line[line_pos++] = (c >= 32 && c <= 126) ? c : '.';
            } else {
                line[line_pos++] = ' ';
            }
        }

        line[line_pos++] = '\n';
        line[line_pos] = 0;

        // Send line
        tcp_write_str(tpcb, line);
    }
}


void cmd_help(const char* args, struct tcp_pcb* tpcb) {
    tcp_write_str(tpcb, "Available commands:\n");
    for (int i = 0; commands[i].name; i++) {
        tcp_write_str(tpcb, "  ");
        tcp_write_str(tpcb, commands[i].name);
        tcp_write_str(tpcb, " - ");
        tcp_write_str(tpcb, commands[i].help);
        tcp_write_str(tpcb, "\n");
    }
    tcp_output(tpcb);
}

void cmd_echo(const char* args, struct tcp_pcb* tpcb) {
    if (args) {
        tcp_write_str(tpcb, args);
    }
    tcp_write_str(tpcb, "\n");
}

void parse_command(const char* input, struct tcp_pcb* tpcb) {
    char cmd[32];
    int i = 0;
    while (input[i] && input[i] != ' ' && i < (int)sizeof(cmd)-1) {
        cmd[i] = input[i];
        i++;
    }
    cmd[i] = 0;

    const char* args = 0;
    if (input[i] == ' ') args = input + i + 1;

    for (int j = 0; commands[j].name; j++) {
        const char* a = cmd;
        const char* b = commands[j].name;
        int eq = 1;
        while (*a && *b) {
            if (*a != *b) { eq = 0; break; }
            a++; b++;
        }
        if (*a || *b) eq = 0;
        if (eq) {
            commands[j].func(args, tpcb);
            return;
        }
    }
    // Unknown command
    tcp_write_str(tpcb, "Unknown command: ");
    tcp_write(tpcb, cmd, strlen(cmd), TCP_WRITE_FLAG_COPY);
    tcp_write_str(tpcb, "\n");
}

typedef struct {
    char rx_buffer[RX_BUFFER_SIZE];
    int rx_len;
} tcp_conn_state_t;

static err_t tcp_recv_callback(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    tcp_conn_state_t *state = (tcp_conn_state_t *)arg;
    if (!p) {
        tcp_close(tpcb);
        return ERR_OK;
    }

    int copy_len = p->tot_len;
    if (state->rx_len + copy_len >= RX_BUFFER_SIZE) {
        state->rx_len = 0;
    }
    memcpy(state->rx_buffer + state->rx_len, p->payload, copy_len);
    state->rx_len += copy_len;

    while (1) {
        int newline_pos = -1;
        for (int i = 0; i < state->rx_len; i++) {
            if (state->rx_buffer[i] == '\n' || state->rx_buffer[i] == '\r') {
                newline_pos = i;
                break;
            }
        }
        if (newline_pos == -1) break;

        state->rx_buffer[newline_pos] = 0;

        parse_command(state->rx_buffer, tpcb);

        tcp_write(tpcb, "> ", 2, TCP_WRITE_FLAG_COPY);
        tcp_output(tpcb);

        int remain = state->rx_len - (newline_pos + 1);
        memmove(state->rx_buffer, state->rx_buffer + newline_pos + 1, remain);
        state->rx_len = remain;
    }

    pbuf_free(p);
    tcp_recved(tpcb, copy_len);
    return ERR_OK;
}

static err_t tcp_accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err) {
    static tcp_conn_state_t state; // static so no malloc needed
    memset(&state, 0, sizeof(state));
    tcp_arg(newpcb, &state);
    tcp_recv(newpcb, tcp_recv_callback);

    const char *msg = "JOX030-BIOS\n> ";
    tcp_write(newpcb, msg, strlen(msg), TCP_WRITE_FLAG_COPY);
    tcp_output(newpcb);
    active_pcb = newpcb;
    return ERR_OK;
}

void console_init(void) {
    struct tcp_pcb *pcb = tcp_new();
    tcp_bind(pcb, IP_ADDR_ANY, 23);
    pcb = tcp_listen(pcb);
    tcp_accept(pcb, tcp_accept_callback);
}
