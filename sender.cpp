#include <fcntl.h>          // open()
#include <unistd.h>         // read()
#include <math.h>
#include <stdio.h>          // printf, fprintf
#include "OFDMplots.h"

struct
{
    unsigned int length;    // in array elements
    unsigned int size;      // in bytes, including frame header
    
    unsigned char receiver;
    double *buffer;         // pointer for element access
    unsigned char *bytes;   // pointer for byte access

    double *buffer2;         // pointer for element access
    unsigned char receiver2;
    unsigned char *bytes2;   // pointer for byte access

} debugData;

int main(int argc, char** argv)
{
    int pipe = open("testFifo", O_WRONLY);
    if(pipe < 0)
    {
        printf("failed to get file descriptor\n");
        return 0;
    }

    int sampleRate = 42*1000;
    //int sampleRate = 60 * 4;
    double samplePeriod = 1. / sampleRate;
    double t = 0;
    int fps = 60;
    int samplesPerFrame = sampleRate / fps;
    debugData.length = samplesPerFrame;
    debugData.size = sizeof(double) * debugData.length * 2 + sizeof(debugData.size) + sizeof(debugData.receiver);
    debugData.receiver = 0;
    debugData.buffer = (double*)malloc(debugData.size);
    debugData.bytes = (unsigned char*)debugData.buffer;
    debugData.buffer2 = (double*)malloc(debugData.size);
    debugData.receiver2 = 1;
    debugData.bytes2 = (unsigned char*)debugData.buffer2;

    unsigned char magic = 100;
    unsigned char magicString[10];
    for(int i = 0; i < 10; i++)
    {
        magicString[i] = magic;
    }

    while(1)
    {
        for(unsigned int i = 0; i < debugData.length; i++)
        {
            debugData.buffer[i*2] = t;
            debugData.buffer[i*2+1] = sin(t * 2. * M_PI * sampleRate / 32) + cos(t * 2. * M_PI * sampleRate / 9.323) + cos(t * 2. * M_PI * 100);

            debugData.buffer2[i*2] = cos(t*2*M_PI*30201) * sin(t*2*M_PI*4.88923);
            debugData.buffer2[i*2+1] = sin(t*2*M_PI*5000) * sin(t*2*M_PI*4.123123);
            //debugData.buffer[i*2+1] = sin(t * 2. * M_PI * 1);
            t += samplePeriod;
        }

        // send a magic number to indicate frame start
        write(pipe, &magicString, 10);
        write(pipe, &debugData.size, sizeof(debugData.size));
        write(pipe, &debugData.receiver, sizeof(debugData.receiver));
        write(pipe, debugData.bytes, debugData.size);
        //write(pipe, "\n", 1);
        write(pipe, &magicString, 10);
        write(pipe, &debugData.size, sizeof(debugData.size));
        write(pipe, &debugData.receiver2, sizeof(debugData.receiver2));
        write(pipe, debugData.bytes2, debugData.size);

        usleep(1000000/fps);
    }

    close(pipe);

    return 0;
}
