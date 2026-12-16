#include <juce_audio_processors_headless/juce_audio_processors_headless.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

// Offline source-level experiment. No devices, external plugins or files are opened.
class DelayProcessor final : public juce::AudioProcessor
{
public:
    DelayProcessor() : AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::mono(), true)
        .withOutput ("Output", juce::AudioChannelSet::mono(), true)) {}

    void setDelay (int samples)
    {
        delay = samples;
        setLatencySamples (samples);
    }

    void prepareToPlay (double, int) override
    {
        ring.assign (static_cast<size_t> (std::max (delay, 1)), 0.0f);
        cursor = 0;
    }

    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        if (delay == 0)
            return;

        auto* samples = buffer.getWritePointer (0);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto input = samples[i];
            samples[i] = ring[cursor];
            ring[cursor] = input;
            cursor = (cursor + 1) % ring.size();
        }
    }

    const juce::String getName() const override { return "Synthetic delay"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    int delay = 0;
    size_t cursor = 0;
    std::vector<float> ring;
};

static void require (bool condition, const char* message)
{
    if (! condition)
        throw std::runtime_error (message);
}

static void runAtBlockSize (int blockSize)
{
    using Graph = juce::AudioProcessorGraph;
    using IO = Graph::AudioGraphIOProcessor;
    constexpr auto noUpdate = Graph::UpdateKind::none;
    Graph graph;
    graph.setPlayConfigDetails (1, 1, 48000.0, blockSize);
    graph.setNonRealtime (true);

    const auto input = graph.addNode (std::make_unique<IO> (IO::audioInputNode), {}, noUpdate);
    const auto output = graph.addNode (std::make_unique<IO> (IO::audioOutputNode), {}, noUpdate);
    auto delayOwner = std::make_unique<DelayProcessor>();
    auto* delay = delayOwner.get();
    const auto effect = graph.addNode (std::move (delayOwner), {}, noUpdate);
    require (input && output && effect, "could not add nodes");
    require (graph.addConnection ({{input->nodeID, 0}, {output->nodeID, 0}}, noUpdate), "dry connection failed");
    require (graph.addConnection ({{input->nodeID, 0}, {effect->nodeID, 0}}, noUpdate), "effect input failed");
    require (graph.addConnection ({{effect->nodeID, 0}, {output->nodeID, 0}}, noUpdate), "effect output failed");

    // Impulses include both sides of several block boundaries. Every run starts
    // after processing was released, with cleared processor state and a rebuilt graph.
    const std::vector<int> impulses {0, 63, 64, 65, 255, 256, 257, 1003};
    constexpr int frames = 4096;
    const std::vector<int> delays {0, 37, 512, 777, 0};
    for (size_t pass = 0; pass < delays.size(); ++pass)
    {
        const auto latency = delays[pass];
        delay->setDelay (latency);
        graph.prepareToPlay (48000.0, blockSize);
        graph.rebuild();
        require (graph.getLatencySamples() == latency, "graph reported wrong latency");

        juce::AudioBuffer<float> buffer (1, blockSize);
        juce::MidiBuffer midi;
        std::vector<float> actual (frames), expected (frames, 0.0f);
        for (const auto impulse : impulses)
            expected[static_cast<size_t> (impulse + latency)] = 0.5f;

        for (int start = 0; start < frames; start += blockSize)
        {
            const auto count = std::min (blockSize, frames - start);
            buffer.setSize (1, count, false, false, true);
            buffer.clear();
            for (const auto impulse : impulses)
                if (impulse >= start && impulse < start + count)
                    buffer.setSample (0, impulse - start, 0.25f);

            midi.clear();
            graph.processBlock (buffer, midi);
            std::copy_n (buffer.getReadPointer (0), count, actual.begin() + start);
        }

        double maximumError = 0.0;
        for (int i = 0; i < frames; ++i)
        {
            require (std::isfinite (actual[i]), "graph output was not finite");
            maximumError = std::max (maximumError, std::abs (static_cast<double> (actual[i] - expected[i])));
        }

        std::cout << "block=" << blockSize << " delay=" << latency
                  << " pass=" << pass + 1 << " graph_latency=" << graph.getLatencySamples()
                  << " max_error=" << maximumError << '\n';
        require (maximumError == 0.0, "parallel paths did not align exactly");
        graph.releaseResources();
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI initialiseMessages;
    try
    {
        std::cout << "JUCE " << JUCE_MAJOR_VERSION << '.' << JUCE_MINOR_VERSION
                  << '.' << JUCE_BUILDNUMBER << " offline mono PDC impulse probe\n";
        for (const auto blockSize : {64, 127, 256, 1024})
            runAtBlockSize (blockSize);
        std::cout << "PASS 20 runs; 4096 frames each; exact summed impulses\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
