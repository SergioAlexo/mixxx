#include "waveform/renderers/waveformrenderersignalbase.h"

#include <gtest/gtest.h>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "engine/enginepregain.h"
#include "test/mixxxtest.h"
#include "waveform/renderers/waveformwidgetrenderer.h"

namespace {

const QString kGroup = QStringLiteral("[Channel1]");
const QString kEffectGroup = QStringLiteral("[EqualizerRack1_[Channel1]_Effect1]");

class TestSignalRenderer : public WaveformRendererSignalBase {
  public:
    using WaveformRendererSignalBase::getGains;
    using WaveformRendererSignalBase::WaveformRendererSignalBase;

    void onSetup(const QDomNode&) override {
    }
    void draw(QPainter*, QPaintEvent*) override {
    }
};

class WaveformRendererSignalBaseTest : public MixxxTest {
  protected:
    void expectGains(WaveformRendererSignalBase::Options options,
            float low,
            float mid,
            float high) {
        TestSignalRenderer renderer(&m_waveformWidgetRenderer, options);
        ASSERT_TRUE(renderer.init());
        renderer.setLowVisualGain(2.0);
        renderer.setMidVisualGain(3.0);
        renderer.setHighVisualGain(0.5);
        float gains[3] = {};
        renderer.getGains(nullptr, &gains[0], &gains[1], &gains[2]);
        EXPECT_FLOAT_EQ(low, gains[0]);
        EXPECT_FLOAT_EQ(mid, gains[1]);
        EXPECT_FLOAT_EQ(high, gains[2]);
    }

    ControlObject m_eqEnabled{ConfigKey(kGroup, QStringLiteral("filterWaveformEnable"))};
    ControlObject m_lowEq{ConfigKey(kEffectGroup, QStringLiteral("parameter1"))};
    ControlObject m_midEq{ConfigKey(kEffectGroup, QStringLiteral("parameter2"))};
    ControlObject m_highEq{ConfigKey(kEffectGroup, QStringLiteral("parameter3"))};
    ControlObject m_lowKill{ConfigKey(kEffectGroup, QStringLiteral("button_parameter1"))};
    ControlObject m_midKill{ConfigKey(kEffectGroup, QStringLiteral("button_parameter2"))};
    ControlObject m_highKill{ConfigKey(kEffectGroup, QStringLiteral("button_parameter3"))};
    WaveformWidgetRenderer m_waveformWidgetRenderer{kGroup};
};

TEST_F(WaveformRendererSignalBaseTest, IgnoreEqGain) {
    m_eqEnabled.set(1.0);
    m_lowEq.set(0.5);
    m_midEq.set(1.0);
    m_highEq.set(4.0);
    m_midKill.set(1.0);

    // EQ knobs, kill switches and visual gains
    expectGains(WaveformRendererSignalBase::Option::None, 1.0f, 0.0f, 2.0f);
    // Only the visual gains
    expectGains(WaveformRendererSignalBase::Option::IgnoreEqGain, 2.0f, 3.0f, 0.5f);

    // No per-band gain at all if EQs are disabled
    m_eqEnabled.set(0.0);
    expectGains(WaveformRendererSignalBase::Option::None, 1.0f, 1.0f, 1.0f);
    expectGains(WaveformRendererSignalBase::Option::IgnoreEqGain, 1.0f, 1.0f, 1.0f);
}

TEST_F(WaveformRendererSignalBaseTest, IgnorePregain) {
    ControlObject passthrough(ConfigKey(kGroup, QStringLiteral("passthrough")));
    ControlObject rateRatio(ConfigKey(kGroup, QStringLiteral("rate_ratio")));
    ControlObject trackSamples(ConfigKey(kGroup, QStringLiteral("track_samples")));
    rateRatio.set(1.0);
    trackSamples.set(1000.0);
    EnginePregain enginePregain(kGroup);
    ControlObject::set(ConfigKey("[ReplayGain]", "ReplayGainEnabled"), 1.0);
    ControlObject::set(ConfigKey("[ReplayGain]", "ReplayGainBoost"), 1.0);
    ControlObject::set(ConfigKey(kGroup, "replaygain"), 0.5);

    WaveformWidgetRenderer waveformWidgetRenderer(kGroup);
    ASSERT_TRUE(waveformWidgetRenderer.init());
    TestSignalRenderer renderer(
            &waveformWidgetRenderer, WaveformRendererSignalBase::Option::None);
    TestSignalRenderer ignoringRenderer(
            &waveformWidgetRenderer, WaveformRendererSignalBase::Option::IgnoreEqGain);

    // Also with the knob turned down completely
    for (const double pregain : {1.0, 2.0, 0.0}) {
        ControlObject::set(ConfigKey(kGroup, "pregain"), pregain);
        CSAMPLE buffer[2] = {};
        enginePregain.process(buffer, 2);
        waveformWidgetRenderer.onPreRender();
        float gain = -1;
        renderer.getGains(&gain, nullptr, nullptr, nullptr);
        EXPECT_FLOAT_EQ(static_cast<float>(0.5 * pregain), gain);
        // Only ReplayGain
        ignoringRenderer.getGains(&gain, nullptr, nullptr, nullptr);
        EXPECT_FLOAT_EQ(0.5f, gain);
    }
}

} // namespace
