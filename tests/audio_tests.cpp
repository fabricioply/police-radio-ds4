#include "audio/output.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

int failures = 0;
void check(bool result, const char* name) {
    std::cout << (result ? "PASS " : "FAIL ") << name << '\n';
    if (!result) ++failures;
}
int main() {
    // Selecting by friendly name would route to the wrong physical device.
    const std::vector<ds4::EndpointInfo> devices{{L"id-a", L"Wireless Controller"}, {L"id-b", L"Wireless Controller"}};
    auto selected = ds4::select_endpoint(devices, L"id-b");
    check(selected && selected->id == L"id-b", "endpoint_selection_requires_exact_id");
    check(!ds4::select_endpoint(devices, L"Wireless Controller"), "name_is_not_an_endpoint_id");
    check(!ds4::select_endpoint(devices, L""), "empty_id_never_selects_default");
    auto tone = ds4::make_test_tone(48000, 2);
    check(tone.size() == 48000, "tone_is_500ms_stereo");
    check(!tone.empty() && std::any_of(tone.begin(), tone.end(), [](float x){return std::abs(x) > 0.02f;}), "tone_has_audible_signal");
    check(!tone.empty() && std::all_of(tone.begin(), tone.end(), [](float x){return std::isfinite(x) && std::abs(x) <= 0.030001f;}), "tone_amplitude_limited");
    check(!tone.empty() && tone.front() == 0.0f && std::abs(tone.back()) < 0.0001f, "tone_has_click_prevention_ramps");
    bool rejects_zero = false;
    try { ds4::make_test_tone(0, 2); } catch(const std::invalid_argument&) { rejects_zero = true; }
    check(rejects_zero, "invalid_sample_rate_rejected");
    check(!ds4::playback_wait_result(WAIT_TIMEOUT).ok, "stalled_device_terminates_with_error");
    check(!ds4::playback_wait_result(WAIT_FAILED).ok, "failed_wait_terminates_with_error");
    check(ds4::playback_wait_result(WAIT_OBJECT_0).ok, "signalled_device_can_render");
    const auto stronger = ds4::make_test_tone(48000, 2, 0.10f);
    check(std::any_of(stronger.begin(), stronger.end(), [](float x){return std::abs(x) > 0.09f;}), "requested_gain_reaches_output_samples");
    check(std::all_of(stronger.begin(), stronger.end(), [](float x){return std::abs(x) <= 0.100001f;}), "requested_gain_does_not_clip");
    bool rejects_excessive = false;
    try { ds4::make_test_tone(48000, 2, 0.26f); } catch(const std::invalid_argument&) { rejects_excessive = true; }
    check(rejects_excessive, "excessive_test_gain_rejected");
    bool rejects_nan = false;
    try { ds4::make_test_tone(48000, 2, std::numeric_limits<float>::quiet_NaN()); } catch(const std::invalid_argument&) { rejects_nan = true; }
    check(rejects_nan, "nonfinite_test_gain_rejected");
    float endpoint_volume = 0;
    bool endpoint_muted = false;
    check(ds4::get_endpoint_volume(L"", endpoint_volume, endpoint_muted).code == E_INVALIDARG, "volume_read_requires_explicit_device");
    check(ds4::set_endpoint_volume(L"", 0.5f).code == E_INVALIDARG, "volume_write_never_selects_default");
    check(ds4::set_endpoint_volume(L"invalid", 1.01f).code == E_INVALIDARG, "volume_above_100_percent_rejected");
    check(ds4::set_endpoint_volume(L"invalid", std::numeric_limits<float>::quiet_NaN()).code == E_INVALIDARG, "nonfinite_endpoint_volume_rejected");
    return failures ? 1 : 0;
}
