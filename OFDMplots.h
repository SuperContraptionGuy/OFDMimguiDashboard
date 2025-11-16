typedef struct __attribute__((__packed__))
{
    double x;
    double y;
} xy_packed_t;

typedef struct __attribute__((__packed__))
{
    unsigned int channel;
    double i;
    double q;
} iqch_packed_t;

typedef struct
{
    double x;
    double y;
} xy_t;

typedef struct
{
    unsigned int channel;
    double i;
    double q;
} iqch_t;

enum
{
    RAW_SAMPLES_PLOT,
    RETIMED_SAMPLES_PLOT,
    XY_PLOT,
    IQCH_PLOT,
    WAVEFORM_PLOT_OLD,
};

typedef struct __attribute__((__packed__))
{
    unsigned int length_bytes;  // length including two unsigned int
    unsigned char receiver;
} frameHeader_t;

typedef struct
{
    unsigned int length_bytes;  // size in bytes
    unsigned int offset_bytes;    // mark for the beginning of the array

    union
    {
        frameHeader_t *header;
        unsigned char *byteBuffer;
    };

} buffer_t;

typedef struct
{
    unsigned int length;
    unsigned int offset;
    double *buffer;
} buffer_double_t;

typedef struct
{
    unsigned int length;
    unsigned int offset;
    xy_t *buffer;
} buffer_xy_t;

typedef struct
{
    unsigned int channels;  // length of first index
    unsigned int length;    // length represents length of second index, historical depth
    unsigned int offset;    // offset in history, along symbol index axis
    //xy_t **iqchBuffer;   // doubly indexed, iqchBuffer[channel][symbol index]
    iqch_t *iqchBuffer;   // indexed like iqchBuffer[channel*length + symbol index]
} iqch_buffer_t;

typedef struct __attribute__((__packed__))
{
    unsigned int index;
    double sample;
} waveform_packed_t;

typedef struct
{
    unsigned int index;
    double sample;
} waveform_t;

typedef struct
{
    unsigned int length;
    unsigned int offset;
    waveform_t *buffer;
} buffer_waveform_t;

typedef struct
{
    buffer_t buffer;  // read buffer
    unsigned int remainder; // bytes left to receive
} pipeRead_t;

typedef struct
{
    int initialized;
    pipeRead_t pipeRead;
    int readingPacket;
    int magicCounter;

    // different end points
    buffer_xy_t rawWaveformBuffer;
    buffer_xy_t retimedWaveformBuffer;
    buffer_xy_t xyBuffer;
    iqch_buffer_t iqBuffer;
    buffer_xy_t waveformBufferold;

} debugData_t;

typedef struct
{
    int pipe;
    char *line;

    bool showWindow;
    bool *showImguiDemo;
    bool *showImplotDemo;

    debugData_t debugData;
    //pipeRead_t pipeReader;

} windowState;

void processFifo();
void setupWindow(windowState*, bool*, bool*);
void drawWindow(windowState*);
void resizeBuffer(buffer_t*, unsigned int);
