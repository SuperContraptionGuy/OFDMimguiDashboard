#include <fcntl.h>          // open()
#include <unistd.h>         // read()
#include <math.h>

struct
{
    unsigned int length;    // in array elements
    unsigned int size;      // in bytes
    double *buffer;         // pointer for element access
    unsigned char *bytes;   // pointer for byte access

} debugData;

int main(int argc, char** argv)
{
    int pipe = open("testFifo", 'w');
    int sampleRate = 192*1000;
    double samplePeriod = 1. / sampleRate;
    double t = 0;
    int fps = 60;
    int samplesPerFrame = sampleRate / fps;
    debugData.length = samplesPerFrame;
    debugData.size = sizeof(double) * debugData.length;
    debugData.buffer = (double*)malloc(debugData.size);

    while(1)
    {
        for(int i = 0; i < debugData.length; i++)
        {
            debugData.buffer[i] = sin(t * 2. * M_PI * 5000);
            t += samplePeriod;
        }

        write(pipe, &debugData.size, sizeof(debugData.size));
        write(pipe, debugData.bytesOFDMplots.cpp, debugData.size);
    }

    return 0;
}
