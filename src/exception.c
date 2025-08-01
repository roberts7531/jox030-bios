#include <stdint.h>
#include "exception.h"
#include "uart.h"
#include "gpu.h"
#include <stdbool.h>
#include "util.h"
#include <stdio.h>

struct StackFrame0* stackFrame;


void printStackFrame(struct StackFrame0* frame) {
    printf("SR: %08X PC: %08X TYPE: %08X\n", frame->sr, frame->pc, frame->excType);
}

volatile bool isRed  = false;
volatile int dummy2;
void __attribute__((interrupt)) screenFlashHandler(void){
    
    dummy2 = UART_READ_REGS->stopCounter;
    dummy2 = UART_READ_REGS->ISR;
    struct Color color;
    color.green = 0;
    color.blue = 0;
    if(isRed){
        color.red = 0;
        setColor(0,&color);
        isRed =false;
    }else{
        color.red = 0xff;
        setColor(0,&color);
        isRed = true;
    }

}
void print_char(char);
void trap15_handler(void) __attribute__((naked));
void trap15_handler(void) {
    __asm__ volatile (
        // Save registers we'll touch
        "movem.l %d0-%d1/%a0,-(%sp)\n"

        // Check if D0 == 6
        "cmpi.l #6, %d0\n"
        "bne.w 1f\n"

        // Get character from D1 (lower byte)
        "move.b %d1, -(%sp)\n"
        "bsr print_char\n"
        "addq.l #1, %sp\n"

        "1:\n"
        // Restore registers and return from exception
        "movem.l (%sp)+, %d0-%d1/%a0\n"
        "rte\n"
    );
}
void __attribute__((interrupt)) genericHandler(void){
    
    stackFrame = (struct StackFrame0*)((uint32_t*)__builtin_frame_address(0) + 1);
    printf("\nException!\n");
    //setMode(GPU_MODE_COLOR);
    //volatile uint8_t* vram = (uint8_t*)GPU_VRAM_BASE;
    //for(uint32_t i = 0;i<65536;i++){
    //    *(vram+i) = 0;
    //}
    //struct Color color;
    //color.red = 0xff;
    //color.green = 0;
    //color.blue = 0;
    //setColor(0,&color);
    //installHandler(30,(uint32_t)screenFlashHandler);
    printStackFrame(stackFrame);
    printf("\n");
    for(;;);
}

void installHandler(int vector, uint32_t handler){
    uint32_t* vectorBase = (uint32_t*)0x0;
    vectorBase += vector;
    *vectorBase = handler;
}



void initializeGenericHandling() {
    uint32_t* vector = (uint32_t*)0x0;

    for (int i = 2; i < 255; i++) {
        vector[i] = (uint32_t)genericHandler;
    }

    // Vector 47 = address 0xBC = trap #15
    vector[47] = (uint32_t)trap15_handler;
}