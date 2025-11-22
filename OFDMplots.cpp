#include "imgui.h"
#include "implot.h"
#include "imgui_internal.h"
#include <fcntl.h>          // open()
#include <unistd.h>         // read()
#include "OFDMplots.h"
#include <bits/stdc++.h>

void demos(windowState *state)
{
    ImGui::Checkbox("Demo Window", state->showImguiDemo);      // Edit bools storing our window open/close state
    ImGui::Checkbox("Plot Demo Window", state->showImplotDemo);      // Edit bools storing our window open/close state
}

void barf(windowState *state)
{
    ImGui::Text("welp. I guess I live here now.");
}

void testFifo(windowState *state)
{
    // test out pipe interaction
    char newLine[100];
    int n = read(state->pipe, newLine, 100);
    if(n > 0)
        state->line = newLine;

    ImGui::Text("test pipe, send some characters to the\ntestFifo named pipe to see it here:");
    if(state->line != NULL)
        ImGui::Text(state->line);
}

void readPipe(windowState *state)
{
    if(!state->debugData.initialized)
    {
        state->debugData.pipeRead.remainder = 0;
        state->debugData.pipeRead.buffer.length_bytes = 100;
        //state->debugData.pipeRead.buffer.length_bytes = state->debugData.pipeRead.remainder;
        state->debugData.pipeRead.buffer.byteBuffer = (unsigned char*)malloc(state->debugData.pipeRead.buffer.length_bytes);
        state->debugData.pipeRead.buffer.offset_bytes = 0;

        state->debugData.waveformBufferold.length = 192000*0.1;
        state->debugData.waveformBufferold.offset = 0;
        state->debugData.waveformBufferold.buffer = (xy_t*)malloc(sizeof(xy_t) * state->debugData.waveformBufferold.length);

        state->debugData.rawWaveformBuffer.length = 192000*1;
        state->debugData.rawWaveformBuffer.offset = 0;
        state->debugData.rawWaveformBuffer.buffer = (xy_t*)malloc(sizeof(xy_t) * state->debugData.rawWaveformBuffer.length);

        state->debugData.retimedWaveformBuffer.length = 44100*1;
        state->debugData.retimedWaveformBuffer.offset = 0;
        state->debugData.retimedWaveformBuffer.buffer = (xy_t*)malloc(sizeof(xy_t) * state->debugData.retimedWaveformBuffer.length);

        state->debugData.xyBuffer.length = 44100/60;
        state->debugData.xyBuffer.offset = 0;
        state->debugData.xyBuffer.buffer = (xy_t*)malloc(sizeof(xy_t) * state->debugData.xyBuffer.length);

        state->debugData.iqBuffer.length = 300;
        state->debugData.iqBuffer.channels = 1<<13;
        state->debugData.iqBuffer.offset = 0;
        state->debugData.iqBuffer.iqchBuffer = (iqch_t*)malloc(sizeof(iqch_t) * state->debugData.iqBuffer.channels * state->debugData.iqBuffer.length);

        state->debugData.magicCounter = 0;
        state->debugData.readingPacket = 0;

        state->debugData.initialized = 1;
    }
    int received = 1;
    // some debug statistics
    static int failed_packets = 0;
    static int partial_failed_packets = 0;
    static int started_packets = 0;
    static int succeeded_packets = 0;
    static int total_bytes = 0;
    while(received > 0)
    {
        if(state->debugData.pipeRead.remainder <= 0)
        {
            // time to injest a new packet
            // search for the magic number to indicate start of frame
            unsigned char value;
            // check for the preamble followed by the sync byte '0'
            //while(state->debugData.magicCounter < 10 && (received = read(state->pipe, &value, 1)) == 1 && value != 0)   // if you found the magic byte, start reading a frame, otherwise keep reading available bytes
            while(state->debugData.magicCounter < 10 && !state->debugData.readingPacket)   // if you found the magic byte, start reading a frame, otherwise keep reading available bytes
            //while(state->debugData.magicCounter < 10)   // if you found the magic byte, start reading a frame, otherwise keep reading available bytes
            {
                received = read(state->pipe, &value, 1);
                if(received < 0)
                {
                    int no = errno;
                    //printf("read error searching for preamble no %d: %s\n", no, strerror(no));
                    return;
                }
                total_bytes += received;

                if(received == 0)
                    return; // if nothing is ready to read, then just exit

                if(value == (unsigned char)170)
                    state->debugData.magicCounter++;
                else    // any other character received, reset the counter
                {
                    if(state->debugData.magicCounter > 0)
                        partial_failed_packets++;
                    else
                        failed_packets++;
                    state->debugData.magicCounter = 0;
                }

            } // if you found the magic byte, start reading a frame, otherwise keep reading available bytes
            state->debugData.magicCounter = 0; // reset counter for next packet
            state->debugData.readingPacket = 1;
            //received = read(state->pipe, &value, 1);
            //total_bytes += received;
            if(value != 0 && 0)
                return;
            started_packets++;

            received = read(state->pipe, state->debugData.pipeRead.buffer.byteBuffer, sizeof(state->debugData.pipeRead.buffer.header->length_bytes));
            if(received < 0)
            {
                int no = errno;
                //printf("read error reading length no %d: %s\n", no, strerror(no));
                return;
            }
            total_bytes += received;

            unsigned int newSize;
            newSize = state->debugData.pipeRead.buffer.header->length_bytes;

            if(received > 0 && newSize >= sizeof(*state->debugData.pipeRead.buffer.header))
            {
                // check if we didn't receive a whole 4 bytes to define the size of the packet
                if(received < sizeof(state->debugData.pipeRead.buffer.header->length_bytes))
                {
                    printf("didn't recieve a whole length\n");
                    return;
                }

                // check for packet too big (prob a spurious magic byte sequence that should be ignored
                if(newSize > 1000000)
                {
                    printf("probably packet too big, skipping this one\n");
                    return;
                }

                state->debugData.pipeRead.remainder = newSize - received;

                // resize buffer if needed
                if(newSize > state->debugData.pipeRead.buffer.length_bytes)
                    resizeBuffer(&state->debugData.pipeRead.buffer, newSize);
                state->debugData.pipeRead.buffer.offset_bytes = received;
            }

        }
        if(state->debugData.pipeRead.remainder > 0)
        {
            // continue recieving an in progress packet
            received = read(state->pipe, &state->debugData.pipeRead.buffer.byteBuffer[state->debugData.pipeRead.buffer.offset_bytes], state->debugData.pipeRead.remainder);
            if(received < 0)
            {
                int no = errno;
                //printf("read error mid packet no %d: %s\n", no, strerror(no));
                return;
            }
            total_bytes += received;
            if(received > 0)
            {
                state->debugData.pipeRead.buffer.offset_bytes += received;
                state->debugData.pipeRead.remainder -= received;

                if(state->debugData.pipeRead.remainder <= 0)
                {
                    succeeded_packets++;
                    state->debugData.readingPacket = 0;
                    // done recieving packet, now route it to correct data structure
                    // and unpack the received bytes
                    unsigned char *start = (unsigned char*)&(((frameHeader_t*)state->debugData.pipeRead.buffer.byteBuffer)[1]);
                    xy_packed_t *xyView = (xy_packed_t*)start;
                    iqch_packed_t *iqchView = (iqch_packed_t*)start;
                    double *doubleView = (double*)start;
                    switch(state->debugData.pipeRead.buffer.header->receiver)
                    {
                        case RAW_SAMPLES_PLOT:
                            {
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(xy_packed_t); i++)
                                {
                                    //state->debugData.rawWaveformBuffer.buffer[state->debugData.rawWaveformBuffer.offset].x = xyView[i].x;
                                    state->debugData.rawWaveformBuffer.buffer[state->debugData.rawWaveformBuffer.offset].x = fmod(xyView[i].x, 1);
                                    state->debugData.rawWaveformBuffer.buffer[state->debugData.rawWaveformBuffer.offset].y = xyView[i].y;
                                    state->debugData.rawWaveformBuffer.offset = (state->debugData.rawWaveformBuffer.offset + 1) % state->debugData.rawWaveformBuffer.length;
                                }
                                break;
                            }
                        case RETIMED_SAMPLES_PLOT:
                            {
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(xy_packed_t); i++)
                                {
                                    //state->debugData.retimedWaveformBuffer.buffer[state->debugData.retimedWaveformBuffer.offset].x = xyView[i].x;
                                    state->debugData.retimedWaveformBuffer.buffer[state->debugData.retimedWaveformBuffer.offset].x = fmod(xyView[i].x, 1);
                                    state->debugData.retimedWaveformBuffer.buffer[state->debugData.retimedWaveformBuffer.offset].y = xyView[i].y;
                                    state->debugData.retimedWaveformBuffer.offset = (state->debugData.retimedWaveformBuffer.offset + 1) % state->debugData.retimedWaveformBuffer.length;
                                }
                                break;
                            }
                        case XY_PLOT:
                            {
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(xy_packed_t); i++)
                                {
                                    state->debugData.xyBuffer.buffer[state->debugData.xyBuffer.offset].x = xyView[i].x;
                                    state->debugData.xyBuffer.buffer[state->debugData.xyBuffer.offset].y = xyView[i].y;
                                    state->debugData.xyBuffer.offset = (state->debugData.xyBuffer.offset + 1) % state->debugData.xyBuffer.length;
                                }
                                break;
                            }
                        case IQCH_PLOT:
                            {
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(iqch_packed_t); i++)
                                //for(int channel = 0; channel < state->debugData.iqBuffer.channels; channel++)
                                {
                                    //state->debugData.iqBuffer.buffer[state->debugData.iqBuffer.offset].x = xyView[i].x;
                                    unsigned int channel = iqchView[i].channel;
                                    if(channel < state->debugData.iqBuffer.channels)
                                    {
                                        state->debugData.iqBuffer.iqchBuffer[channel*state->debugData.iqBuffer.length + state->debugData.iqBuffer.offset].channel = channel;
                                        state->debugData.iqBuffer.iqchBuffer[channel*state->debugData.iqBuffer.length + state->debugData.iqBuffer.offset].i = iqchView[channel].i;
                                        state->debugData.iqBuffer.iqchBuffer[channel*state->debugData.iqBuffer.length + state->debugData.iqBuffer.offset].q = iqchView[channel].q;
                                    } else
                                        printf("received more channels than expected.");
                                }
                                state->debugData.iqBuffer.offset = (state->debugData.iqBuffer.offset + 1) % state->debugData.iqBuffer.length;
                                break;
                            }
                        case WAVEFORM_PLOT_OLD:
                            {
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(xy_packed_t); i++)
                                {
                                    state->debugData.waveformBufferold.buffer[state->debugData.waveformBufferold.offset].x = fmod(xyView[i].x, 0.1);
                                    //state->debugData.waveformBuffer.buffer[state->debugData.waveformBuffer.offset].x = xyView[i].x;
                                    state->debugData.waveformBufferold.buffer[state->debugData.waveformBufferold.offset].y = xyView[i].y;
                                    state->debugData.waveformBufferold.offset = (state->debugData.waveformBufferold.offset + 1) % state->debugData.waveformBufferold.length;
                                }
                                break;
                            }
                        default:
                            {
                                printf("got somthin else: %d\n", state->debugData.pipeRead.buffer.header->receiver);
                                break;
                            }

                    }
                }
            }
        }
    }

}

void waveformPlot(windowState *state)
{
    // check the input for stuff, only if we are on the waveform tab
    readPipe(state);

    if (ImPlot::BeginPlot("Waveform", ImVec2(ImGui::GetContentRegionAvail().x,ImGui::GetContentRegionAvail().y / 4)))
    {
        ImPlotAxisFlags_ flags = ImPlotAxisFlags_None;
        // plot
        ImPlot::SetupAxes("time (s)", "amplitude", flags, flags);
        ImPlot::SetupAxisLimits(ImAxis_X1,0, 0.1);
        ImPlot::SetupAxisLimits(ImAxis_Y1,-4,4);
        /*
        ImPlot::PlotLine("old",
						 &state->debugData.waveformBufferold.buffer[0].x,
						 &state->debugData.waveformBufferold.buffer[0].y,
						 state->debugData.waveformBufferold.offset,
						 0,
						 0,
						 sizeof(xy_t));
        ImPlot::PlotLine("old",
						 &state->debugData.waveformBufferold.buffer[state->debugData.waveformBufferold.offset].x,
						 &state->debugData.waveformBufferold.buffer[state->debugData.waveformBufferold.offset].y,
						 state->debugData.waveformBufferold.length - state->debugData.waveformBufferold.offset,
						 0,
						 0,
						 sizeof(xy_t));
        */
        ImPlot::PlotLine("Raw Samples",
						 &state->debugData.rawWaveformBuffer.buffer[0].x,
						 &state->debugData.rawWaveformBuffer.buffer[0].y,
						 state->debugData.rawWaveformBuffer.length,
						 flags,
						 state->debugData.rawWaveformBuffer.offset,
						 sizeof(state->debugData.rawWaveformBuffer.buffer[0]));
        ImPlot::PlotLine("Retimed Samples",
						 &state->debugData.retimedWaveformBuffer.buffer[0].x,
						 &state->debugData.retimedWaveformBuffer.buffer[0].y,
						 state->debugData.retimedWaveformBuffer.length,
						 flags,
						 state->debugData.retimedWaveformBuffer.offset,
						 sizeof(state->debugData.retimedWaveformBuffer.buffer[0]));

        ImPlot::EndPlot();
    }

    ImVec2 avail = ImGui::GetContentRegionAvail();
    float lineHeight = ImGui::GetFrameHeightWithSpacing();
    float size = std::min(avail.x, avail.y - lineHeight);

    int totalSteps = 1<<13;
    static int compositeChannelNumber = 1;
    static bool showAllChannels = 0;

    if (ImPlot::BeginPlot("XY plot", ImVec2(size, size)))
    {
        ImPlotAxisFlags_ flags = ImPlotAxisFlags_None;
        // plot
        /*
        ImPlot::PlotScatter("##Data 1",
                &state->debugData.xyBuffer.buffer[0].x,
                &state->debugData.xyBuffer.buffer[0].y,
                state->debugData.xyBuffer.length,
                0,
                0,
                sizeof(xy_t));
        */
        //ImPlot::SetNextMarkerStyle(IMPLOT_AUTO, 1.0, IMPLOT_AUTO_COL, 0.5, IMPLOT_AUTO_COL);
        //ImPlot::SetNextMarkerStyle(ImPlotMarker_Square, 6, ImPlot::GetColormapColor(1), IMPLOT_AUTO, ImPlot::GetColormapColor(1));
        if(showAllChannels)
        {
            int offset = (state->debugData.iqBuffer.offset + state->debugData.iqBuffer.length - 1) % state->debugData.iqBuffer.length;
            ImPlot::PushStyleVar(ImPlotStyleVar_FillAlpha, 0.1f);
            ImPlot::PushStyleVar(ImPlotStyleVar_MarkerSize, 1.0f);
            ImPlot::PushStyleVar(ImPlotStyleVar_MarkerWeight, 0.0f);
            ImPlot::PlotScatter("##Data2",
                    &state->debugData.iqBuffer.iqchBuffer[offset].i,
                    &state->debugData.iqBuffer.iqchBuffer[offset].q,
                    totalSteps,
                    0,
                    0,
                    state->debugData.iqBuffer.length * sizeof(iqch_t));
            ImPlot::PopStyleVar();
            ImPlot::PopStyleVar();
            ImPlot::PopStyleVar();

        } else {
            ImPlot::PushStyleVar(ImPlotStyleVar_FillAlpha, 0.25f);
            ImPlot::PushStyleVar(ImPlotStyleVar_MarkerSize, 4.0f);
            ImPlot::PushStyleVar(ImPlotStyleVar_MarkerWeight, 0.0f);
            ImPlot::PlotScatter("##Data2",
                    &state->debugData.iqBuffer.iqchBuffer[compositeChannelNumber*state->debugData.iqBuffer.length].i,
                    &state->debugData.iqBuffer.iqchBuffer[compositeChannelNumber*state->debugData.iqBuffer.length].q,
                    state->debugData.iqBuffer.length,
                    0,
                    0,
                    sizeof(iqch_t));
            ImPlot::PopStyleVar();
            ImPlot::PopStyleVar();
            ImPlot::PopStyleVar();
        }
        ImPlot::EndPlot();
    }

    ImGui::SetNextItemWidth(size);
    ImGui::DragInt("##Channel Number", &compositeChannelNumber, 1, 0, totalSteps - 1, "Channel Number: %d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::Checkbox("Show All Channels", &showAllChannels);      // Edit bools storing our window open/close state
    if(ImGui::Button("Clear"))
    {
        // clear scatter plot data
        for(int k = 0; k < totalSteps; k++)
        {
            for(int i = 0; i < state->debugData.iqBuffer.length; i++)
            {
                state->debugData.iqBuffer.iqchBuffer[k * state->debugData.iqBuffer.length + i].i = 0;
                state->debugData.iqBuffer.iqchBuffer[k * state->debugData.iqBuffer.length + i].q = 0;
            }
        }
    }

}


void tabLayout(windowState *state)
{
    ImGuiTabBarFlags tab_bar_flags = ImGuiTabBarFlags_None;
    if (ImGui::BeginTabBar("MyTabBar", tab_bar_flags))
    {
        if (ImGui::BeginTabItem("Demos"))
        {
            demos(state);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Barf"))
        {
            barf(state);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("FIFO"))
        {
            testFifo(state);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Waveform"))
        {
            waveformPlot(state);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void drawWindow(windowState *state)
{

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);

    ImGui::Begin("main window", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize);
    ImGui::BringWindowToDisplayBack(ImGui::GetCurrentWindow());

    tabLayout(state);

    ImGui::End();
    ImGui::PopStyleVar(1);
}

void setupWindow(windowState *state, bool *showDemo, bool *showPlotDemo)
{
    //state->pipe = open("testFifo", O_RDONLY | O_NONBLOCK);
    state->pipe = open("../../OFDMoveraudio/data/testFifo", O_RDONLY | O_NONBLOCK);
    state->line = NULL;

    state->showWindow = true;
    state->showImguiDemo = showDemo;
    state->showImplotDemo = showPlotDemo;

    state->debugData.initialized = 0;
}

void resizeBuffer(buffer_t *buffer, unsigned int newSize)
{
    unsigned char* newBuffer = (unsigned char*)malloc(newSize);

    //unsigned int oldIndex = buffer->offset_bytes;
    unsigned int oldIndex = 0;
    unsigned int newIndex = 0;
    for( ; newIndex < buffer->length_bytes; newIndex++)
    {
        newBuffer[newIndex] = buffer->byteBuffer[oldIndex];
        oldIndex = (oldIndex + 1) % buffer->length_bytes;
    }

    free(buffer->byteBuffer);
    buffer->byteBuffer = newBuffer;
    buffer->length_bytes = newSize;
    //buffer->offset_bytes = newIndex;
}

// resize the history length of the buffer, keeping other properties
void resizeIQBuffer(iqch_buffer_t *buffer, unsigned int newSize)
{
    //xy_t (*newBuffer)[buffer->channels] = (xy_t*[])malloc(sizeof(xy_t) * buffer->channels * newSize);
    iqch_t *newBuffer = (iqch_t*)malloc(sizeof(iqch_t) * buffer->channels * newSize);

    for(int channel = 0; channel < buffer->channels; channel++)
    {
        for(int symbolIndex = 0; symbolIndex < buffer->length; symbolIndex++)
        {
            // not done yet
        }
    }

    buffer->iqchBuffer = newBuffer;
    buffer->length = newSize;
}
