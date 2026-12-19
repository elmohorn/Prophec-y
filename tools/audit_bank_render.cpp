// Render one bank entry through the engine, Character and final Master.
#include "CharacterFx.h"
#include "OutputStage.h"
#include "FactoryHeadroom.h"
#include "p6/SysexStream.h"
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char **argv)
{
    if (argc < 10 || argc > 12)
    {
        std::cerr << "bank.syx index rate seconds device position output.f32 wheel autoLevel [collection [protection]]\n";
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    const auto bank = p6::decodeP6SysexStream(bytes);
    const int index = std::stoi(argv[2]), rate = std::stoi(argv[3]), seconds = std::stoi(argv[4]);
    const int device = std::stoi(argv[5]), position = std::stoi(argv[6]);
    if (!bank.errors.empty() || index < 0 || static_cast<std::size_t>(index) >= bank.entries.size() ||
        rate < 8000 || rate > 192000 || seconds < 1 || seconds > 60 || device < 0 ||
        device >= p6plugin::kCharacterTypes || position < 0 || position > 1)
        return 3;

    p6::P6Engine engine;
    engine.prepare(rate, 2);
    const auto &patch = bank.entries[index].patch;
    engine.loadPatch(patch);
    engine.setModWheel(std::stod(argv[8]));
    p6plugin::CharacterFx fx;
    fx.prepare(rate);
    p6plugin::CharacterState state;
    p6plugin::applyFactoryCharacterVoicings(state);
    state.autoLevel = std::stoi(argv[9]) != 0;
    state.type = device;
    state.position = position;
    fx.setState(state);
    fx.setModWheel(static_cast<float>(engine.modWheel()));
    engine.setCharacterInsert(
        &fx, [](void *ctx, p6::StereoSample x) noexcept
        { return static_cast<p6plugin::CharacterFx *>(ctx)->process(x); }, fx.beforeEffects());
    p6plugin::OutputStage master;
    const auto trim = p6plugin::factoryAttenuation(argc >= 11 ? argv[10] : "", patch.bank,
                                                   patch.program, patch.name);
    master.prepare(rate, p6plugin::kNewMasterDb, trim);
    master.setProtection(argc == 12 && std::stoi(argv[11]) != 0);
    for (int note : {48, 52, 55, 60, 64, 67})
        engine.noteOn(note, 1.);
    std::ofstream out(argv[7], std::ios::binary);
    for (int i = 0; i < rate * seconds; ++i)
    {
        fx.advanceRoute();
        const auto x = engine.process();
        const auto y = master.process(static_cast<float>(x.left) * fx.routeGain(),
                                      static_cast<float>(x.right) * fx.routeGain());
        out.write(reinterpret_cast<const char *>(y.data()), 2 * sizeof(float));
    }
    out.close();
    std::cout << patch.name;
    return out ? 0 : 4;
}
