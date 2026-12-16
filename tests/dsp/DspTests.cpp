#include "TestSuites.h"

#include <exception>
#include <iostream>

int main()
{
    try
    {
        cyfrin::test::runEngineTests();
        cyfrin::test::runDelayTests();
        cyfrin::test::runDigitalDelayTests();
        cyfrin::test::runSpecialDelayTests();
        cyfrin::test::runReverbTests();
        cyfrin::test::runFilterTests();
        cyfrin::test::runToneStackEqualizerTests();
        cyfrin::test::runOctaverTests();
        cyfrin::test::runPitchShifterTests();
        cyfrin::test::runDetuneTests();
        cyfrin::test::runHarmonizerTests();
        cyfrin::test::runExpressionPitchTests();
        cyfrin::test::runPolyphonicPitchTests();
        cyfrin::test::runFreezeTests();
        cyfrin::test::runSwellTests();
        cyfrin::test::runFeedbackSimulatorTests();
        cyfrin::test::runGuitarSynthTests();
        cyfrin::test::runStereoWidthTests();
        cyfrin::test::runPhaseInverterTests();
        cyfrin::test::runStereoBalanceTests();
        cyfrin::test::runBranchMixerTests();
        cyfrin::test::runAbyRouterTests();
        cyfrin::test::runCleanBlendTests();
        cyfrin::test::runDriveTests();
        cyfrin::test::runDriveAliasingTests();
        cyfrin::test::runFuzzAndSaturationTests();
        cyfrin::test::runDynamicsTests();
        cyfrin::test::runNoiseControlTests();
        cyfrin::test::runTailTests();
        cyfrin::test::runSerialTailTests();
        cyfrin::test::runBranchTailTests();
        cyfrin::test::runConvolutionTailTests();
        cyfrin::test::runChorusAndFlangerTests();
        cyfrin::test::runPhaserTests();
        cyfrin::test::runOtherModulationTests();
        cyfrin::test::runCabinetTests();
        cyfrin::test::runMicrophoneTests();
        cyfrin::test::runCabinetRoomTests();
        cyfrin::test::runNeuralModelTests();
        cyfrin::test::runNamRateConversionTests();
        cyfrin::test::runSignalRoutingTests();
        cyfrin::test::runAmplifierTests();
        cyfrin::test::runEffectPresetTests();
        std::cout << "DSP, WAV, order and cabinet integration tests passed\n";
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
