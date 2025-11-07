#include "imgui.h"
#include "implot.h"
#include "imgui_internal.h"
#include <fcntl.h>          // open()
#include <unistd.h>         // read()
#include "OFDMplots.h"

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

        state->debugData.rawWaveformBuffer.length = 192000*10;
        state->debugData.rawWaveformBuffer.offset = 0;
        state->debugData.rawWaveformBuffer.buffer = (double*)malloc(sizeof(double) * state->debugData.rawWaveformBuffer.length);

        state->debugData.retimedWaveformBuffer.length = 44100*10;
        state->debugData.retimedWaveformBuffer.offset = 0;
        state->debugData.retimedWaveformBuffer.buffer = (double*)malloc(sizeof(double) * state->debugData.retimedWaveformBuffer.length);

        state->debugData.xyBuffer.length = 44100/60;
        state->debugData.xyBuffer.offset = 0;
        state->debugData.xyBuffer.buffer = (xy_t*)malloc(sizeof(xy_t) * state->debugData.xyBuffer.length);

        state->debugData.magicCounter = 0;

        state->debugData.initialized = 1;
    }
    int received = 1;
    while(received > 0)
    {
        if(state->debugData.pipeRead.remainder <= 0)
        {
            // time to injest a new packet
            // search for the magic number to indicate start of frame
            unsigned char value;
            while(state->debugData.magicCounter < 10)   // if you found the magic byte, start reading a frame, otherwise keep reading available bytes
            {
                received = read(state->pipe, &value, 1);
                if(value == (unsigned char)170)
                    state->debugData.magicCounter++;
                else if(received <= 0)
                    return; // if nothing is ready to read, then just exit
                else    // any other character received, reset the counter
                    state->debugData.magicCounter = 0;

            } // if you found the magic byte, start reading a frame, otherwise keep reading available bytes
            state->debugData.magicCounter = 0; // reset counter for next packet

            received = read(state->pipe, state->debugData.pipeRead.buffer.byteBuffer, sizeof(state->debugData.pipeRead.buffer.header->length_bytes));

            unsigned int newSize;
            newSize = state->debugData.pipeRead.buffer.header->length_bytes;

            if(received > 0 && newSize >= sizeof(*state->debugData.pipeRead.buffer.header))
            {
                if(received < sizeof(state->debugData.pipeRead.buffer.header->length_bytes))
                    printf("didn't recieve a whole length");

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
            if(received > 0)
            {
                state->debugData.pipeRead.buffer.offset_bytes += received;
                state->debugData.pipeRead.remainder -= received;

                if(state->debugData.pipeRead.remainder <= 0)
                {
                    // done recieving packet, now route it to correct data structure
                    // and unpack the received bytes
                    unsigned char *start = (unsigned char*)&(((frameHeader_t*)state->debugData.pipeRead.buffer.byteBuffer)[1]);
                    switch(state->debugData.pipeRead.buffer.header->receiver)
                    {
                        case WAVEFORM_PLOT_OLD:
                            {
                                xy_packed_t *xyView = (xy_packed_t*)start;
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(xy_packed_t); i++)
                                {
                                    state->debugData.waveformBufferold.buffer[state->debugData.waveformBufferold.offset].x = fmod(xyView[i].x, 0.1);
                                    //state->debugData.waveformBuffer.buffer[state->debugData.waveformBuffer.offset].x = xyView[i].x;
                                    state->debugData.waveformBufferold.buffer[state->debugData.waveformBufferold.offset].y = xyView[i].y;
                                    state->debugData.waveformBufferold.offset = (state->debugData.waveformBufferold.offset + 1) % state->debugData.waveformBufferold.length;
                                }
                                break;
                            }
                        case RAW_SAMPLES_PLOT:
                            {
                                double *doubleView = (double*)start;
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(double); i++)
                                {
                                    state->debugData.rawWaveformBuffer.buffer[state->debugData.rawWaveformBuffer.offset] = doubleView[i];
                                    state->debugData.rawWaveformBuffer.offset = (state->debugData.rawWaveformBuffer.offset + 1) % state->debugData.rawWaveformBuffer.length;
                                }
                                break;
                            }
                        case RETIMED_SAMPLES_PLOT:
                            {
                                double *doubleView = (double*)start;
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(double); i++)
                                {
                                    state->debugData.retimedWaveformBuffer.buffer[state->debugData.retimedWaveformBuffer.offset] = doubleView[i];
                                    state->debugData.retimedWaveformBuffer.offset = (state->debugData.retimedWaveformBuffer.offset + 1) % state->debugData.retimedWaveformBuffer.length;
                                }
                                break;
                            }
                        case XY_PLOT:
                            {
                                xy_packed_t *xyView = (xy_packed_t*)start;
                                for(int i = 0; i < (state->debugData.pipeRead.buffer.header->length_bytes - sizeof(*state->debugData.pipeRead.buffer.header)) / sizeof(xy_packed_t); i++)
                                {
                                    state->debugData.xyBuffer.buffer[state->debugData.xyBuffer.offset].x = xyView[i].x;
                                    state->debugData.xyBuffer.buffer[state->debugData.xyBuffer.offset].y = xyView[i].y;
                                    state->debugData.xyBuffer.offset = (state->debugData.xyBuffer.offset + 1) % state->debugData.xyBuffer.length;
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

    if (ImPlot::BeginPlot("Waveform", ImVec2(-1,0)))
    {
        ImPlotAxisFlags_ flags = ImPlotAxisFlags_None;
        // plot
        ImPlot::SetupAxes("time (s)", "amplitude", flags, flags);
        ImPlot::SetupAxisLimits(ImAxis_X1,0, 0.1);
        ImPlot::SetupAxisLimits(ImAxis_Y1,-4,4);
        ImPlot::PlotLine("samples",
						 &state->debugData.waveformBufferold.buffer[0].x,
						 &state->debugData.waveformBufferold.buffer[0].y,
						 state->debugData.waveformBufferold.offset,
						 0,
						 0,
						 sizeof(xy_t));
        ImPlot::PlotLine("samples",
						 &state->debugData.waveformBufferold.buffer[state->debugData.waveformBufferold.offset].x,
						 &state->debugData.waveformBufferold.buffer[state->debugData.waveformBufferold.offset].y,
						 state->debugData.waveformBufferold.length - state->debugData.waveformBufferold.offset,
						 0,
						 0,
						 sizeof(xy_t));
        ImPlot::PlotLine("Raw Samples In",
						 state->debugData.rawWaveformBuffer.buffer,
						 state->debugData.rawWaveformBuffer.length,
						 1./192000,
						 0,
						 flags,
						 state->debugData.rawWaveformBuffer.offset,
						 sizeof(double));
        ImPlot::PlotLine("Retimed Samples In",
						 state->debugData.retimedWaveformBuffer.buffer,
						 state->debugData.retimedWaveformBuffer.length,
						 1./44100,
						 0,
						 flags,
						 state->debugData.retimedWaveformBuffer.offset,
						 sizeof(double));

        ImPlot::EndPlot();
    }
    if (ImPlot::BeginPlot("XY plot", ImVec2(800, 800)))
    {
        ImPlotAxisFlags_ flags = ImPlotAxisFlags_None;
        // plot
        ImPlot::PlotScatter("##Data 1",
                &state->debugData.xyBuffer.buffer[0].x,
                &state->debugData.xyBuffer.buffer[0].y,
                state->debugData.xyBuffer.length,
                0,
                0,
                sizeof(xy_t));
        ImPlot::PushStyleVar(ImPlotStyleVar_FillAlpha, 0.25f);
        ImPlot::SetNextMarkerStyle(ImPlotMarker_Square, 6, ImPlot::GetColormapColor(1), IMPLOT_AUTO, ImPlot::GetColormapColor(1));
        //ImPlot::PlotScatter("Data 2", xs2, ys2, 50);
        ImPlot::PopStyleVar();
        ImPlot::EndPlot();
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
