#pragma once

#include <JuceHeader.h>

/**
    Factory presets (built in) + user presets (files on disk).

    One combined list: indices 0..numFactory-1 are factory presets, the rest are
    user presets sorted by name. User presets live in
        Documents/fiftyONE3/CHESTITKA/Presets  (files: <name>.chestitka)
    so they are easy to back up and share. All methods run on the message thread.
*/
class PresetManager : private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState&);
    ~PresetManager() override;

    static int numFactory();
    static juce::String factoryName (int index);

    int  numTotal() const                   { return numFactory() + userFiles.size(); }
    bool isUser (int index) const           { return index >= numFactory() && index < numTotal(); }
    juce::String getName (int index) const;

    void load (int index);
    void loadNext()                         { if (numTotal() > 0) load ((current + 1) % numTotal()); }
    void loadPrevious()                     { if (numTotal() > 0) load ((current - 1 + numTotal()) % numTotal()); }

    /** Step inside one bank (factory or user); returns false if that bank is empty. */
    bool stepInBank (bool userBank, int direction)
    {
        const int first = userBank ? numFactory() : 0;
        const int count = userBank ? numTotal() - numFactory() : numFactory();
        if (count <= 0) return false;
        const bool inBank = userBank ? isUser (current) : current < numFactory();
        const int pos = inBank ? current - first : (direction > 0 ? -1 : 0);
        load (first + ((pos + direction) % count + count) % count);
        return true;
    }
    int numUser() const                     { return numTotal() - numFactory(); }

    /** Saves the current settings as a user preset (overwrites a file of the same name). */
    bool saveUser (const juce::String& name);
    bool deleteUser (int index);
    bool renameUser (int index, const juce::String& newName);
    bool userPresetExists (const juce::String& name) const;

    void refresh();
    juce::File getUserFolder() const;

    int  getCurrent() const                 { return current; }
    juce::String getCurrentName() const     { return currentName; }
    bool isDirty() const                    { return dirty.load(); }

    // project state
    void restore (int index, const juce::String& name, bool wasDirty);

    // set when a preset was loaded (so the processor can send a Program Change out)
    std::atomic<int> programChangedTo { -1 };

    std::function<void()> onChange;        // GUI refresh
    std::atomic<int> savedCounter { 0 };   // GUI shows "SAVED" when this changes
    juce::String lastSavedName;
    std::function<void()> onPresetLoaded;  // processor: tell the host the program changed

private:
    void parameterChanged (const juce::String&, float) override;
    void applyValues (const std::map<juce::String, float>& values);
    static juce::StringArray presetParamIDs();

    juce::AudioProcessorValueTreeState& state;
    juce::Array<juce::File> userFiles;
    int current = 0;
    juce::String currentName;
    std::atomic<bool> dirty { false };
    std::atomic<bool> loading { false };   // read by the listener, which may run on the audio thread
};
