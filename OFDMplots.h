typedef struct __attribute__((__packed__))
{
    double x;
    double y;
} xy_packed_t;

typedef struct
{
    double x;
    double y;
} xy_t;

enum
{
    WAVEFORM_PLOT_OLD,
    RAW_SAMPLES_PLOT,
    XY_PLOT,
    RETIMED_SAMPLES_PLOT,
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
    int magicCounter;

    // different end points
    buffer_xy_t waveformBufferold;
    buffer_double_t rawWaveformBuffer;
    buffer_xy_t xyBuffer;
    buffer_double_t retimedWaveformBuffer;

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
