"""Synthesizes the arcade tank sound set and its listening page, following docs/art-direction.md section 5.

Python standard library only and fully deterministic: the same script always writes the same files.
In shots and hits every source is filtered noise except one short low thump.
The engine is one repeating low pressure pulse, built in three versions (A, B, C) to choose from.
Outputs:
    SourceArt/Audio/<name>.wav          48 kHz, 16-bit, mono
    SourceArt/Audio/tank_mix.json       playback gain per sound, read by the editor job
    Saved/AudioLab/tank_sounds.html     self-contained listening page
"""
import base64
import cmath
import io
import json
import math
import random
import struct
import wave
from pathlib import Path

SAMPLE_RATE = 48000
FULL_SCALE = 32767
TWO_PI = 2.0 * math.pi

AUDIO_DIR = Path(__file__).resolve().parent
PROJECT_DIR = AUDIO_DIR.parent.parent
PAGE_PATH = PROJECT_DIR / "Saved" / "AudioLab" / "tank_sounds.html"
MIX_PATH = AUDIO_DIR / "tank_mix.json"

ONE_SHOT_PEAK_DB = -1.5
PEAK_LIMIT_DB = -1.0
ENGINE_RMS_DB = -20.0              # average RMS of the three engines after loudness matching
ONSET_THRESHOLD_DB = -40.0
FINAL_DRIVE = 1.3

ENGINE_LOOP_SECONDS = 6.4
ENGINE_NAME = "SW_TankEngine"
# Playback speeds at which the targets are checked. The game uses 0.80 (idle) to 1.20 (full speed).
ENGINE_SPEEDS = (0.80, 1.00, 1.20)
ENGINE_PULSE_RISE_SECONDS = 0.002
ENGINE_NOISE_CUTOFF_HZ = 1200.0
ENGINE_HIGHPASS_HZ = 35.0
ENGINE_TICK_SECONDS = 0.003
ENGINE_CYLINDER_TIMING = 0.04         # largest fixed offset, as a fraction of the gap between pulses
ENGINE_TIMING_JITTER = 0.01
ENGINE_LEVEL_JITTER_DB = 0.5
# Slow movement, peak to peak, as whole waves per loop so that the loop stays seamless
ENGINE_LEVEL_MOVE_DB, ENGINE_LEVEL_WAVES = 1.0, 2
ENGINE_LOWPASS_MOVE, ENGINE_LOWPASS_WAVES = 0.12, 3
ENGINE_PITCH_MOVE, ENGINE_PITCH_WAVES = 0.006, 2
# The three directions of docs/art-direction.md. Rate is pulses per second at playback speed 1.0;
# resonances are (Hz, level dB); noise is energy relative to the pulses after the exhaust.
ENGINE_VERSIONS = {
    "A": {"seed": 11, "rate": 45, "cylinders": 8, "unevenness_db": 2.0, "decay": 0.007,
          "resonances": ((75.0, 0.0), (135.0, 0.0), (240.0, 7.0), (420.0, 5.0)), "noise_db": -5.0, "upper_trim_db": -4.5,
          "clatter_band": (700.0, 1800.0), "clatter_db": -24.0, "lowpass_hz": 2200.0, "drive": 1.8},
    "B": {"seed": 12, "rate": 60, "cylinders": 12, "unevenness_db": 1.0, "decay": 0.006,
          "resonances": ((65.0, 0.0), (120.0, -1.0), (210.0, 6.0), (360.0, 3.0)), "noise_db": -7.0, "upper_trim_db": 4.5,
          "clatter_band": (600.0, 1400.0), "clatter_db": -30.0, "lowpass_hz": 1600.0, "drive": 1.5},
    "C": {"seed": 13, "rate": 30, "cylinders": 6, "unevenness_db": 3.0, "decay": 0.010,
          "resonances": ((70.0, 0.0), (125.0, 0.0), (260.0, 8.0), (460.0, 6.0)), "noise_db": -4.0, "upper_trim_db": -4.0,
          "clatter_band": (800.0, 2200.0), "clatter_db": -20.0, "lowpass_hz": 2600.0, "drive": 2.5},
}
ENGINE_RESONANCE_Q = 1.4
# "upper_trim_db" moves the two upper resonances from the guide's values so the band targets hold at all speeds.
# Game feel of the engine, used by the page: pitch and volume follow the smoothed speed ratio
ENGINE_IDLE_PITCH, ENGINE_FULL_PITCH = 0.80, 1.20
ENGINE_IDLE_VOLUME_DB = -5.0
ENGINE_RISE_SECONDS, ENGINE_FALL_SECONDS = 0.45, 0.9   # time to cover 90% of a speed change

VARIATION_NUMBERS = (1, 2, 3)

# The one space shared by every shot and hit: (delay seconds, level dB, low-pass Hz)
REFLECTIONS = ((0.0097, -8.0, 6000.0), (0.0143, -10.0, 5000.0), (0.0208, -11.5, 4300.0),
               (0.0269, -13.5, 3600.0), (0.0347, -15.5, 3000.0), (0.0441, -18.0, 2500.0))
TAIL_START_SECONDS = 0.030
TAIL_SECONDS = 0.30
TAIL_LEVEL_DB = -24.0
SPACE_SEED = 77

# Layer levels tuned to the energy targets. The style guide starts at crack 0 dB for all three and
# thump -6 (shot), -9 (concrete), -8 (tank); the peak-time balance moved to meet the measured shares.
SHOT_CRACK_DB = 2.0
SHOT_THUMP_DB = -6.5
CONCRETE_CRACK_DB = 3.0
CONCRETE_THUMP_DB = -4.0
TANK_CRACK_DB = 0.2
TANK_THUMP_DB = -3.8
SHOT_BODY_TILT_HZ = 700.0
CONCRETE_BODY_TILT_HZ = 350.0
TANK_BODY_TILT_HZ = 4000.0

# Loudest-50-ms level of each sound relative to the cannon shot
MIX_TARGETS_DB = {"SW_TankFire": 0.0, "SW_TankShellImpactTank": -1.0,
                  "SW_TankShellImpactWorld": -3.0, ENGINE_NAME: -15.0}


def decibels_to_gain(decibels):
    return 10.0 ** (decibels / 20.0)


def gain_to_decibels(gain):
    return 20.0 * math.log10(gain) if gain > 0.0 else -math.inf


def seconds_to_samples(seconds):
    return int(round(seconds * SAMPLE_RATE))


def silence(seconds):
    return [0.0] * seconds_to_samples(seconds)


def biquad(samples, filter_type, cutoff_hz, quality=0.707):
    """RBJ cookbook biquad. filter_type is 'lowpass', 'highpass' or 'bandpass'."""
    angle = TWO_PI * cutoff_hz / SAMPLE_RATE
    cosine = math.cos(angle)
    alpha = math.sin(angle) / (2.0 * quality)
    if filter_type == "lowpass":
        feed_forward = ((1.0 - cosine) / 2.0, 1.0 - cosine, (1.0 - cosine) / 2.0)
    elif filter_type == "highpass":
        feed_forward = ((1.0 + cosine) / 2.0, -(1.0 + cosine), (1.0 + cosine) / 2.0)
    else:
        feed_forward = (alpha, 0.0, -alpha)
    normalizer = 1.0 + alpha
    gain_now, gain_previous, gain_older = (value / normalizer for value in feed_forward)
    feedback_previous = -2.0 * cosine / normalizer
    feedback_older = (1.0 - alpha) / normalizer

    input_previous = input_older = output_previous = output_older = 0.0
    filtered = []
    for value in samples:
        result = (gain_now * value + gain_previous * input_previous + gain_older * input_older
                  - feedback_previous * output_previous - feedback_older * output_older)
        input_older, input_previous = input_previous, value
        output_older, output_previous = output_previous, result
        filtered.append(result)
    return filtered


def circular_biquad(samples, filter_type, cutoff_hz, quality=0.707):
    """Filters a loop as if it had been repeating forever: run it twice and keep the second pass."""
    return biquad(samples + samples, filter_type, cutoff_hz, quality)[len(samples):]


def add_layer(target, layer, start_seconds=0.0):
    start_index = seconds_to_samples(start_seconds)
    for offset, value in enumerate(layer[:max(0, len(target) - start_index)]):
        target[start_index + offset] += value


def at_level(samples, level_db):
    """Scales a layer by its loudest 5 ms (RMS), so recipe levels compare loudness and not single peaks."""
    window = seconds_to_samples(0.005)
    loudest = max(sum(value * value for value in samples[start:start + window])
                  for start in range(0, max(1, len(samples) - window + 1), window // 4))
    gain = decibels_to_gain(level_db) / math.sqrt(loudest / window)
    return [value * gain for value in samples]


def normalize_peak(samples, level_db):
    gain = decibels_to_gain(level_db) / max(abs(value) for value in samples)
    return [value * gain for value in samples]


def band(samples, low_hz, high_hz):
    """Steep band limit: two cascaded biquads (24 dB per octave) on each side."""
    for _ in range(2):
        samples = biquad(biquad(samples, "highpass", low_hz), "lowpass", high_hz)
    return samples


def level_wobble(generator, count):
    """Random level steps of 2 to 4 dB every 5 to 20 ms, so that no decay is smooth."""
    gains = []
    current_db = 0.0
    while len(gains) < count:
        length = seconds_to_samples(generator.uniform(0.005, 0.020))
        step_db = generator.uniform(2.0, 4.0) * (1.0 if current_db < 0.0 else -1.0)
        next_db = max(-3.0, min(2.0, current_db + step_db))
        gains.extend(decibels_to_gain(current_db + (next_db - current_db) * offset / length)
                     for offset in range(length))
        current_db = next_db
    return gains[:count]


def decaying_noise(generator, decay_seconds, attack_seconds=0.0, two_stage=True):
    """White noise under a fast-then-slow decay; decay_seconds is roughly the time to fall to 37%."""
    count = seconds_to_samples(attack_seconds + decay_seconds * (6.0 if two_stage else 4.0))
    wobble = level_wobble(generator, count)
    noise = []
    for index in range(count):
        time = index / SAMPLE_RATE
        if time < attack_seconds:
            envelope = time / attack_seconds
        else:
            elapsed = time - attack_seconds
            if two_stage:
                envelope = (0.7 * math.exp(-elapsed / (0.6 * decay_seconds))
                            + 0.3 * math.exp(-elapsed / (2.2 * decay_seconds)))
            else:
                envelope = math.exp(-elapsed / decay_seconds)
        # The last 5 ms close the envelope so that a layer never ends with a step.
        closing = min(1.0, (count - index) / 240.0)
        noise.append(generator.uniform(-1.0, 1.0) * envelope * wobble[index] * closing)
    return noise


def closing_lowpass(samples, start_hz, end_hz, sweep_seconds):
    """Low-pass whose cutoff falls over time, so that the high frequencies die first."""
    filtered = []
    first_stage = second_stage = 0.0
    coefficient = 0.0
    for index, value in enumerate(samples):
        if index % 32 == 0:
            progress = min(1.0, index / SAMPLE_RATE / sweep_seconds)
            cutoff_hz = start_hz * (end_hz / start_hz) ** progress
            coefficient = 1.0 - math.exp(-TWO_PI * cutoff_hz / SAMPLE_RATE)
        first_stage += coefficient * (value - first_stage)
        second_stage += coefficient * (first_stage - second_stage)
        filtered.append(second_stage)
    return filtered


def saturated_body(generator, low_hz, high_hz, decay_seconds, drive, tilt_hz):
    """Driven noise, capped at 9 kHz, that starts bright and closes down to its own band.

    tilt_hz is a gentle low-pass ahead of the drive that gives the noise its weight in the low end.
    """
    body = normalize_peak(biquad(decaying_noise(generator, decay_seconds), "highpass", low_hz), 0.0)
    body = normalize_peak(biquad(body, "lowpass", tilt_hz, 0.5), 0.0)
    drive_normalizer = math.tanh(drive)
    body = [math.tanh(drive * value) / drive_normalizer for value in body]
    body = biquad(body, "lowpass", 9000.0)
    return closing_lowpass(body, 9000.0, high_hz, 0.08)


def crack(generator, low_hz, high_hz, decay_seconds, level_db):
    """Instant broadband click: no attack ramp."""
    noise = decaying_noise(generator, decay_seconds, two_stage=False)
    return at_level(biquad(biquad(noise, "highpass", low_hz), "lowpass", high_hz), level_db)


def resonance(generator, centre_hz, quality, decay_seconds, level_db):
    """Noise-excited resonance: a material colour with no clean note."""
    noise = decaying_noise(generator, decay_seconds, two_stage=False)
    return at_level(biquad(noise, "bandpass", centre_hz, quality), level_db)


def thump(start_hz, end_hz, decay_seconds, level_db, sweep_seconds=0.025):
    """The only pitched source. The limits keep any sweep too low and too short to be heard as a glide."""
    if start_hz > 130.0 or start_hz > 2.0 * end_hz or sweep_seconds > 0.030:
        raise ValueError("thump breaks the pitch rule of the style guide")
    phase = 0.0
    tone = []
    count = seconds_to_samples(decay_seconds * 5.0)
    for index in range(count):
        time = index / SAMPLE_RATE
        frequency = start_hz * (end_hz / start_hz) ** min(1.0, time / sweep_seconds)
        phase += TWO_PI * frequency / SAMPLE_RATE
        envelope = math.exp(-time / decay_seconds) * min(1.0, (count - index) / 480.0)
        tone.append(math.sin(phase) * envelope)
    return at_level(tone, level_db)


def add_space(dry):
    """Early reflections, each darker than the last, then a diffuse noise tail. Identical for all one-shots."""
    wet = list(dry)
    for delay_seconds, level_db, lowpass_hz in REFLECTIONS:
        reflection = biquad(dry, "lowpass", lowpass_hz)
        gain = decibels_to_gain(level_db)
        add_layer(wet, [value * gain for value in reflection], delay_seconds)
    generator = random.Random(SPACE_SEED)
    tail = [generator.uniform(-1.0, 1.0) * math.exp(-index / SAMPLE_RATE / 0.09)
            * min(1.0, index / 960.0)
            * min(1.0, (seconds_to_samples(TAIL_SECONDS) - index) / 2400.0)
            for index in range(seconds_to_samples(TAIL_SECONDS))]
    tail = biquad(biquad(tail, "highpass", 250.0), "lowpass", 3000.0)
    direct_peak = max(abs(value) for value in dry)
    add_layer(wet, at_level(tail, gain_to_decibels(direct_peak) + TAIL_LEVEL_DB), TAIL_START_SECONDS)
    return wet


def finish_one_shot(noise_mix, tone_mix):
    """Shared glue: space, rumble cut, gentle drive, fade to zero, peak normalize.

    Also returns the share of the dry energy that comes from noise.
    """
    noise_energy = sum(value * value for value in noise_mix)
    tone_energy = sum(value * value for value in tone_mix)
    dry = [noise_value + tone_value for noise_value, tone_value in zip(noise_mix, tone_mix)]
    samples = biquad(add_space(dry), "highpass", 40.0)
    samples = normalize_peak(samples, 0.0)
    samples = [math.tanh(FINAL_DRIVE * value) for value in samples]
    fade_length = seconds_to_samples(0.12)
    for offset in range(fade_length):
        samples[len(samples) - fade_length + offset] *= (1.0 - (offset + 1) / fade_length) ** 2
    return normalize_peak(samples, ONE_SHOT_PEAK_DB), noise_energy / (noise_energy + tone_energy)


def build_tank_fire(variation):
    """Cannon shot: double crack, saturated blast, low thump, escaping gas, breech clack."""
    generator = random.Random(2000 + 101 * variation)
    duration = {1: 0.70, 2: 0.74, 3: 0.66}[variation]
    noise_mix = silence(duration)
    tone_mix = silence(duration)
    second_crack_seconds = generator.uniform(0.007, 0.013)

    add_layer(noise_mix, crack(generator, 1800.0, 11000.0, generator.uniform(0.004, 0.005), SHOT_CRACK_DB))
    add_layer(noise_mix, crack(generator, 1800.0, 10000.0, 0.003, SHOT_CRACK_DB - 6.0), second_crack_seconds)
    blast = saturated_body(generator, 150.0, generator.uniform(1350.0, 1650.0),
                           generator.uniform(0.050, 0.068), generator.uniform(2.4, 3.2), SHOT_BODY_TILT_HZ)
    add_layer(noise_mix, at_level(blast, 0.0))
    gas = decaying_noise(generator, generator.uniform(0.12, 0.17), attack_seconds=0.015)
    add_layer(noise_mix, at_level(band(gas, 400.0, 2500.0), -14.0))
    clack_seconds = generator.uniform(0.110, 0.130)
    for centre_hz in (generator.uniform(1600.0, 2100.0), generator.uniform(2900.0, 3700.0)):
        add_layer(noise_mix, resonance(generator, centre_hz, 7.0, 0.005, -22.0), clack_seconds)
        clack_seconds += generator.uniform(0.022, 0.034)

    add_layer(tone_mix, thump(110.0 * generator.uniform(0.97, 1.0), 58.0, 0.080, SHOT_THUMP_DB))
    return finish_one_shot(noise_mix, tone_mix)


def build_impact_world(variation):
    """Shell on concrete: hard crack, stone colour, dull body, then crumbling chips, chunks and dust."""
    generator = random.Random(3000 + 101 * variation)
    duration = {1: 1.10, 2: 1.20, 3: 1.02}[variation]
    noise_mix = silence(duration)
    tone_mix = silence(duration)

    add_layer(noise_mix, crack(generator, 2000.0, 10000.0, generator.uniform(0.004, 0.006), CONCRETE_CRACK_DB))
    add_layer(noise_mix, crack(generator, 2000.0, 9000.0, 0.004, CONCRETE_CRACK_DB - 5.0), generator.uniform(0.006, 0.015))
    resonance_count = generator.randint(6, 8)
    for resonance_index in range(resonance_count):
        # Uneven spacing across 450 to 2800 Hz: one random pick inside each log-spaced slot.
        centre_hz = 450.0 * (2800.0 / 450.0) ** ((resonance_index + generator.random()) / resonance_count)
        add_layer(noise_mix, resonance(generator, centre_hz, generator.uniform(4.0, 8.0),
                                       generator.uniform(0.012, 0.030), -4.0 - generator.uniform(0.0, 3.0)))
    body = saturated_body(generator, 180.0, generator.uniform(850.0, 950.0),
                          generator.uniform(0.052, 0.075), generator.uniform(2.2, 3.2), CONCRETE_BODY_TILT_HZ)
    add_layer(noise_mix, at_level(body, -2.0))

    cluster_count = generator.randint(4, 6)
    cluster_times = [0.045 + 0.70 * (cluster_index / cluster_count) ** 1.3 + generator.uniform(0.0, 0.05)
                     for cluster_index in range(cluster_count)]
    cluster_weights = [0.65 ** cluster_index for cluster_index in range(cluster_count)]
    for _ in range(generator.randint(80, 115)):
        cluster_time = generator.choices(cluster_times, cluster_weights)[0]
        start_seconds = max(0.040, min(0.90, cluster_time + generator.expovariate(1.0 / 0.035) - 0.008))
        level_db = -10.0 - 24.0 * generator.random() ** 0.5 - 6.0 * max(0.0, start_seconds - 0.45)
        centre_hz = 1000.0 * 7.0 ** generator.random()
        add_layer(noise_mix, resonance(generator, centre_hz, generator.uniform(1.0, 3.0),
                                       generator.uniform(0.002, 0.012) / 2.0, max(-34.0, level_db)),
                  start_seconds)

    for _ in range(generator.randint(3, 5)):
        centre_hz = generator.uniform(300.0, 900.0)
        start_seconds = generator.uniform(0.08, 0.30)
        gap_seconds = generator.uniform(0.09, 0.17)
        level_db = generator.uniform(-17.0, -11.0)
        for _ in range(generator.randint(2, 3)):
            add_layer(noise_mix, resonance(generator, centre_hz * generator.uniform(0.95, 1.05), 3.0,
                                           generator.uniform(0.008, 0.014), level_db), start_seconds)
            start_seconds += gap_seconds
            gap_seconds *= generator.uniform(0.5, 0.65)
            level_db -= generator.uniform(4.0, 7.0)

    dust = decaying_noise(generator, generator.uniform(0.25, 0.35), attack_seconds=0.060, two_stage=False)
    add_layer(noise_mix, at_level(band(dust, 1500.0, 6000.0), -30.0))

    add_layer(tone_mix, thump(95.0 * generator.uniform(0.97, 1.03), 55.0, 0.060, CONCRETE_THUMP_DB))
    return finish_one_shot(noise_mix, tone_mix)


def build_impact_tank(variation):
    """Shell on a tank: strike, inharmonic armour plate, hull body, low thump, shrapnel ticks."""
    generator = random.Random(4000 + 101 * variation)
    duration = {1: 0.75, 2: 0.80, 3: 0.70}[variation]
    noise_mix = silence(duration)
    tone_mix = silence(duration)

    add_layer(noise_mix, crack(generator, 1500.0, 9000.0, generator.uniform(0.003, 0.004), TANK_CRACK_DB))
    add_layer(noise_mix, crack(generator, 1500.0, 9000.0, 0.003, TANK_CRACK_DB - 6.0), generator.uniform(0.006, 0.015))

    # Uneven on purpose: no two neighbours share a ratio, so no note can be heard.
    plate_frequencies = (283.0, 367.0, 521.0, 674.0, 941.0, 1187.0, 1630.0, 1990.0,
                         2570.0, 3110.0, 3720.0, 4460.0)
    plate = silence(0.30)
    for centre_hz in plate_frequencies:
        height = math.log(centre_hz / 280.0) / math.log(4500.0 / 280.0)
        decay_seconds = (0.090 - 0.065 * height) * generator.uniform(0.85, 1.0)
        add_layer(plate, resonance(generator, centre_hz * generator.uniform(0.96, 1.04), 22.0,
                                   max(0.025, decay_seconds), generator.uniform(-7.0, 0.0)))
    # Close the ring between 0.22 and 0.30 s.
    ring_start = seconds_to_samples(0.22)
    for index in range(ring_start, len(plate)):
        plate[index] *= (len(plate) - index) / (len(plate) - ring_start)
    add_layer(noise_mix, at_level(plate, -5.0))

    hull = saturated_body(generator, 120.0, 600.0, generator.uniform(0.062, 0.088), generator.uniform(2.2, 3.0), TANK_BODY_TILT_HZ)
    add_layer(noise_mix, at_level(hull, -2.0))

    for _ in range(generator.randint(6, 12)):
        add_layer(noise_mix, resonance(generator, generator.uniform(3000.0, 8000.0), 5.0, 0.003,
                                       -20.0 - generator.uniform(0.0, 5.0)),
                  generator.uniform(0.050, 0.300))

    add_layer(tone_mix, thump(100.0 * generator.uniform(0.97, 1.03), 60.0, 0.060, TANK_THUMP_DB))
    return finish_one_shot(noise_mix, tone_mix)


def energy(samples):
    return sum(value * value for value in samples)


def engine_exhaust(excitation, resonances):
    """Parallel wide resonances, then the rumble cut. Linear, so pulses and noise can be balanced after it."""
    total = [0.0] * len(excitation)
    for centre_hz, level_db in resonances:
        gain = decibels_to_gain(level_db)
        filtered = circular_biquad(excitation, "bandpass", centre_hz, ENGINE_RESONANCE_Q)
        total = [previous + gain * value for previous, value in zip(total, filtered)]
    return circular_biquad(total, "highpass", ENGINE_HIGHPASS_HZ)


def moving_lowpass(samples, cutoff_hz):
    """24 dB per octave low-pass whose cutoff drifts slowly; run twice over the loop to stay seamless."""
    count = len(samples)
    doubled = samples + samples
    for quality in (0.541, 1.307):            # the two sections of a fourth-order Butterworth
        input_previous = input_older = output_previous = output_older = 0.0
        filtered = []
        for index, value in enumerate(doubled):
            if index % 64 == 0:
                drift = 0.5 * ENGINE_LOWPASS_MOVE * math.sin(TWO_PI * ENGINE_LOWPASS_WAVES * index / count)
                angle = TWO_PI * cutoff_hz * (1.0 + drift) / SAMPLE_RATE
                cosine = math.cos(angle)
                alpha = math.sin(angle) / (2.0 * quality)
                gain_now = (1.0 - cosine) / 2.0 / (1.0 + alpha)
                feedback_previous = -2.0 * cosine / (1.0 + alpha)
                feedback_older = (1.0 - alpha) / (1.0 + alpha)
            result = (gain_now * (value + 2.0 * input_previous + input_older)
                      - feedback_previous * output_previous - feedback_older * output_older)
            input_older, input_previous = input_previous, value
            output_older, output_previous = output_previous, result
            filtered.append(result)
        doubled = filtered
    return doubled[count:]


def build_engine(settings):
    """Dry diesel loop: the same low pressure pulse, a fixed cylinder table for the lope, clatter on the pulses.

    Seamless by construction: whole engine cycles, wrapping pulses, circular filters, whole movement waves.
    Returns the samples and the share of the exhaust energy that comes from noise.
    """
    generator = random.Random(settings["seed"])
    sample_count = seconds_to_samples(ENGINE_LOOP_SECONDS)
    pulse_count = round(ENGINE_LOOP_SECONDS * settings["rate"])
    cylinder_count = settings["cylinders"]
    if pulse_count % cylinder_count:
        raise ValueError("the loop must hold a whole number of engine cycles")
    gap = sample_count / pulse_count

    raw_levels = [generator.random() for _ in range(cylinder_count)]
    spread = max(raw_levels) - min(raw_levels)
    level_table = [settings["unevenness_db"] * ((value - min(raw_levels)) / spread - 0.5) for value in raw_levels]
    timing_table = [generator.uniform(-ENGINE_CYLINDER_TIMING, ENGINE_CYLINDER_TIMING) for _ in level_table]

    rise = seconds_to_samples(ENGINE_PULSE_RISE_SECONDS)
    decay = seconds_to_samples(settings["decay"])
    length = rise + 7 * decay
    shape = [0.5 - 0.5 * math.cos(math.pi * offset / rise) if offset < rise
             else math.exp(-(offset - rise) / decay) * min(1.0, (length - offset) / decay)
             for offset in range(length)]
    tick_length = seconds_to_samples(ENGINE_TICK_SECONDS)

    pressure = [0.0] * sample_count
    breath = [0.0] * sample_count
    clatter = [0.0] * sample_count
    pitch_shift = 0.5 * ENGINE_PITCH_MOVE * sample_count / (TWO_PI * ENGINE_PITCH_WAVES)
    for pulse_index in range(pulse_count):
        cylinder = pulse_index % cylinder_count
        jitter = generator.uniform(-ENGINE_TIMING_JITTER, ENGINE_TIMING_JITTER)
        position = (pulse_index + timing_table[cylinder] + jitter) * gap
        position += pitch_shift * math.sin(TWO_PI * ENGINE_PITCH_WAVES * position / sample_count)
        start_index = int(round(position))
        strength = decibels_to_gain(level_table[cylinder]
                                    + generator.uniform(-ENGINE_LEVEL_JITTER_DB, ENGINE_LEVEL_JITTER_DB))
        for offset, envelope in enumerate(shape):
            target = (start_index + offset) % sample_count
            pressure[target] += strength * envelope
            breath[target] += strength * envelope * generator.uniform(-1.0, 1.0)
        for offset in range(tick_length):
            envelope = min(1.0, offset / 12.0) * (1.0 - offset / tick_length) ** 2
            clatter[(start_index + offset) % sample_count] += strength * envelope * generator.uniform(-1.0, 1.0)

    resonances = [(centre_hz, level_db + (settings["upper_trim_db"] if level_index >= 2 else 0.0))
                  for level_index, (centre_hz, level_db) in enumerate(settings["resonances"])]
    pressure = engine_exhaust(pressure, resonances)
    breath = engine_exhaust(circular_biquad(breath, "lowpass", ENGINE_NOISE_CUTOFF_HZ), resonances)
    breath_ratio = 10.0 ** (settings["noise_db"] / 10.0)
    breath_gain = math.sqrt(breath_ratio * energy(pressure) / energy(breath))
    body = [low + breath_gain * noise for low, noise in zip(pressure, breath)]

    body = normalize_peak(body, 0.0)
    drive_normalizer = math.tanh(settings["drive"])
    body = [math.tanh(settings["drive"] * value) / drive_normalizer for value in body]

    low_hz, high_hz = settings["clatter_band"]
    for _ in range(2):
        clatter = circular_biquad(circular_biquad(clatter, "highpass", low_hz), "lowpass", high_hz)
    clatter_gain = decibels_to_gain(settings["clatter_db"]) * math.sqrt(energy(body) / energy(clatter))
    loop = [value + clatter_gain * metal for value, metal in zip(body, clatter)]

    loop = circular_biquad(moving_lowpass(loop, settings["lowpass_hz"]), "highpass", ENGINE_HIGHPASS_HZ)
    mean = sum(loop) / sample_count
    loop = [(value - mean) * decibels_to_gain(0.5 * ENGINE_LEVEL_MOVE_DB
                                              * math.sin(TWO_PI * ENGINE_LEVEL_WAVES * index / sample_count))
            for index, value in enumerate(loop)]
    return loop, breath_ratio / (1.0 + breath_ratio)


def loudness_rms(samples):
    """RMS after the K-weighting of ITU-R BS.1770 (48 kHz), a better match for heard loudness than plain RMS."""
    stages = (((1.53512485958697, -2.69169618940638, 1.19839281085285), (-1.69065929318241, 0.73248077421585)),
              ((1.0, -2.0, 1.0), (-1.99004745483398, 0.99007225036621)))
    weighted = samples + samples
    for (gain_now, gain_previous, gain_older), (feedback_previous, feedback_older) in stages:
        input_previous = input_older = output_previous = output_older = 0.0
        filtered = []
        for value in weighted:
            result = (gain_now * value + gain_previous * input_previous + gain_older * input_older
                      - feedback_previous * output_previous - feedback_older * output_older)
            input_older, input_previous = input_previous, value
            output_older, output_previous = output_previous, result
            filtered.append(result)
        weighted = filtered
    return math.sqrt(energy(weighted[len(samples):]) / len(samples))


def build_matched_engines():
    """The three versions at equal loudness, their average plain RMS at ENGINE_RMS_DB."""
    engines = {letter: build_engine(settings) for letter, settings in ENGINE_VERSIONS.items()}
    matched = {}
    for letter, (samples, noise_share) in engines.items():
        gain = 1.0 / loudness_rms(samples)
        matched[letter] = ([value * gain for value in samples], noise_share)
    mean_db = sum(gain_to_decibels(math.sqrt(energy(samples) / len(samples)))
                  for samples, _ in matched.values()) / len(matched)
    overall = decibels_to_gain(ENGINE_RMS_DB - mean_db)
    return {letter: ([value * overall for value in samples], noise_share)
            for letter, (samples, noise_share) in matched.items()}


def to_pcm(samples):
    return [max(-FULL_SCALE, min(FULL_SCALE, int(round(value * FULL_SCALE)))) for value in samples]


def wav_bytes(pcm):
    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as writer:
        writer.setnchannels(1)
        writer.setsampwidth(2)
        writer.setframerate(SAMPLE_RATE)
        writer.writeframes(struct.pack("<%dh" % len(pcm), *pcm))
    return buffer.getvalue()


def fast_fourier_transform(values):
    """Recursive radix-2 FFT; the length must be a power of two."""
    size = len(values)
    if size == 1:
        return values
    even = fast_fourier_transform(values[0::2])
    odd = fast_fourier_transform(values[1::2])
    step = cmath.exp(-2j * math.pi / size)
    twiddle = 1.0 + 0j
    lower = []
    upper = []
    for even_value, odd_value in zip(even, odd):
        rotated = twiddle * odd_value
        lower.append(even_value + rotated)
        upper.append(even_value - rotated)
        twiddle *= step
    return lower + upper


def power_spectrum(samples):
    """Whole-file FFT power (no window, zero padded) and the width of one bin in Hz."""
    size = 1
    while size < len(samples):
        size *= 2
    spectrum = fast_fourier_transform([complex(value) for value in samples] + [0j] * (size - len(samples)))
    return [abs(value) ** 2 for value in spectrum[:size // 2 + 1]], SAMPLE_RATE / size


def share_above(power, bin_hz, frequency_hz):
    return sum(power[math.ceil(frequency_hz / bin_hz):]) / sum(power)


def energy_shares(samples):
    """Shares of the energy above 4 kHz, below 250 Hz and above 150 Hz."""
    power, bin_hz = power_spectrum(samples)
    return (share_above(power, bin_hz, 4000.0), 1.0 - share_above(power, bin_hz, 250.0),
            share_above(power, bin_hz, 150.0))


def pulse_correlation(samples, pulse_rate):
    """Circular autocorrelation of the loop below 300 Hz near the firing period: (peak value, lag in ms)."""
    step = 16
    low = circular_biquad(circular_biquad(samples, "lowpass", 300.0), "lowpass", 300.0)[::step]
    reduced_rate = SAMPLE_RATE / step
    expected = reduced_rate / pulse_rate
    total = energy(low)
    return max((sum(value * low[index - lag] for index, value in enumerate(low)) / total,
                1000.0 * lag / reduced_rate)
               for lag in range(int(expected * 0.9), int(expected * 1.1) + 2))


def loudest_window_db(samples, window_seconds=0.050):
    """RMS of the loudest window, stepping by 1 ms."""
    window = seconds_to_samples(window_seconds)
    running = [0.0]
    for value in samples:
        running.append(running[-1] + value * value)
    loudest = max(running[start + window] - running[start] for start in range(0, len(samples) - window + 1, 48))
    return gain_to_decibels(math.sqrt(loudest / window))


def measure(name, pcm, noise_share):
    """Prints the measurements of one shot or hit and returns its loudest 50 ms and the targets it misses."""
    samples = [value / FULL_SCALE for value in pcm]
    peak = max(abs(value) for value in samples)
    rms = math.sqrt(energy(samples) / len(samples))
    above_4k, below_250, above_150 = energy_shares(samples)
    loudest = loudest_window_db(samples)
    threshold = decibels_to_gain(ONSET_THRESHOLD_DB)
    onset = 1000.0 * next(index for index, value in enumerate(samples) if abs(value) >= threshold) / SAMPLE_RATE
    print(f"{name:28s} {len(pcm) / SAMPLE_RATE:5.3f} s  peak {gain_to_decibels(peak):6.2f}  "
          f"RMS {gain_to_decibels(rms):6.2f}  loudest50 {loudest:6.2f}  >4k {100 * above_4k:4.1f}%  "
          f"<250 {100 * below_250:4.1f}%  >150 {100 * above_150:4.1f}%  noise {100 * noise_share:4.1f}%  "
          f"onset {onset:4.2f} ms  first {pcm[0]}  last {pcm[-1]}")
    is_tank_hit = "ImpactTank" in name
    is_concrete = "ImpactWorld" in name
    low, high = (0.10, 0.20) if is_tank_hit else (0.10, 0.22) if is_concrete else (0.06, 0.15)
    checks = {"peak": peak <= decibels_to_gain(PEAK_LIMIT_DB), "above 150 Hz": above_150 >= 0.60,
              "above 4 kHz": low <= above_4k <= high, "below 250 Hz": 0.20 <= below_250 <= 0.40,
              "noise share": noise_share >= (0.65 if is_tank_hit else 0.80), "onset": onset <= 0.2,
              "last sample": pcm[-1] == 0}
    if not checks["peak"]:
        raise ValueError(name + " exceeds the peak limit")
    return loudest, [f"{name}: {target}" for target, is_met in checks.items() if not is_met]


def measure_engine(name, pcm, noise_share, pulse_rate):
    """Prints the measurements of one engine loop and returns its loudest 50 ms and the targets it misses."""
    samples = [value / FULL_SCALE for value in pcm]
    peak = max(abs(value) for value in samples)
    rms = math.sqrt(energy(samples) / len(samples))
    loudest = loudest_window_db(samples)
    steps = sorted(abs(pcm[index + 1] - pcm[index]) for index in range(len(pcm) - 1))
    wrap_step = abs(pcm[0] - pcm[-1])
    percentile = steps[int(len(steps) * 0.99)]
    correlation, lag_ms = pulse_correlation(samples, pulse_rate)
    print(f"{name:28s} {len(pcm) / SAMPLE_RATE:5.3f} s  peak {gain_to_decibels(peak):6.2f}  "
          f"RMS {gain_to_decibels(rms):6.2f}  loudness {gain_to_decibels(loudness_rms(samples)):6.2f}  "
          f"loudest50 {loudest:6.2f}  noise {100 * noise_share:4.1f}%\n"
          f"    wrap step {wrap_step} (median {steps[len(steps) // 2]}, 99th {percentile}, max {steps[-1]})  "
          f"autocorrelation {correlation:.2f} at {lag_ms:.1f} ms (firing period {1000.0 / pulse_rate:.1f} ms)")
    checks = {"peak": peak <= decibels_to_gain(PEAK_LIMIT_DB), "wrap step": wrap_step <= percentile,
              "noise 15-30%": 0.15 <= noise_share <= 0.30, "repeating pulse": correlation >= 0.4}
    power, bin_hz = power_spectrum(samples)
    for speed in ENGINE_SPEEDS:
        # Playing at this speed multiplies every frequency by it, so the band edges are divided instead.
        below_150 = 1.0 - share_above(power, bin_hz, 150.0 / speed)
        above_600 = share_above(power, bin_hz, 600.0 / speed)
        above_2k = share_above(power, bin_hz, 2000.0 / speed)
        middle = 1.0 - below_150 - above_600
        print(f"    speed {speed:.2f}: <150 {100 * below_150:4.1f}%  150-600 {100 * middle:4.1f}%  "
              f">600 {100 * above_600:4.1f}%  >2k {100 * above_2k:4.2f}%")
        checks[f"<150 at {speed:.2f}"] = 0.50 <= below_150 <= 0.72
        checks[f"150-600 at {speed:.2f}"] = 0.25 <= middle <= 0.40
        checks[f">600 at {speed:.2f}"] = above_600 <= 0.10
        checks[f">2k at {speed:.2f}"] = above_2k <= 0.01
    if not checks["peak"]:
        raise ValueError(name + " exceeds the peak limit")
    return loudest, [f"{name}: {target}" for target, is_met in checks.items() if not is_met]


PAGE_TEMPLATE = """<!doctype html>
<html lang="it">
<head>
<meta charset="utf-8">
<title>Suoni del carro armato</title>
<style>
body { font-family: system-ui, sans-serif; background: #1d2126; color: #e8e8e8; max-width: 900px; margin: 24px auto; padding: 0 16px; }
section { background: #282e35; border-radius: 8px; padding: 12px 16px; margin-bottom: 16px; }
button { padding: 6px 14px; margin-right: 8px; cursor: pointer; }
canvas { display: block; width: 100%; height: 80px; margin: 6px 0 12px; background: #15181c; border-radius: 4px; }
</style>
</head>
<body>
<h1>Suoni del carro armato</h1>
<p>Premi un pulsante per ascoltare. Prova sia con le casse del portatile sia con il telefono.</p>
<p>I singoli pulsanti suonano il file cos\u00ec com'\u00e8; la scena usa i livelli del mix di gioco.</p>
<p>Motore: tre versioni allo stesso volume. "Guida" simula minimo, accelerazione, piena velocit&agrave;, frenata e minimo. La "Scena" usa la versione scelta.</p>
<section><button id="scene">Scena</button><button id="sceneStop">Ferma la scena</button></section>
<div id="sounds"></div>
<script>
const SOUND_GROUPS = __SOUND_GROUPS__;
const MIX_GAINS = __MIX_GAINS__;
const DRIVE = __DRIVE__;
let sceneEngine = 0;
let sceneSources = [];
let audioContext = null;
let engineSource = null;

function getContext() {
  if (!audioContext) { audioContext = new AudioContext({ sampleRate: __SAMPLE_RATE__ }); }
  audioContext.resume();
  return audioContext;
}

// The WAV header written by the script is always 44 bytes, followed by 16-bit mono PCM.
function decodeSamples(base64Text) {
  const binary = atob(base64Text);
  const bytes = Uint8Array.from(binary, character => character.charCodeAt(0));
  const view = new DataView(bytes.buffer);
  const samples = new Float32Array((bytes.length - 44) / 2);
  for (let index = 0; index < samples.length; index++) { samples[index] = view.getInt16(44 + index * 2, true) / 32768; }
  return samples;
}

function createSource(samples, gain = 1) {
  const context = getContext();
  const buffer = context.createBuffer(1, samples.length, __SAMPLE_RATE__);
  buffer.copyToChannel(samples, 0);
  const source = context.createBufferSource();
  source.buffer = buffer;
  const volume = context.createGain();
  volume.gain.value = gain;
  source.connect(volume).connect(context.destination);
  source.volume = volume.gain;
  return source;
}

function drawWaveform(canvas, samples) {
  canvas.width = 860;
  canvas.height = 80;
  const painter = canvas.getContext("2d");
  painter.fillStyle = "#7fd1ff";
  const samplesPerColumn = samples.length / canvas.width;
  for (let column = 0; column < canvas.width; column++) {
    let lowest = 0, highest = 0;
    for (let index = Math.floor(column * samplesPerColumn); index < (column + 1) * samplesPerColumn && index < samples.length; index++) {
      lowest = Math.min(lowest, samples[index]);
      highest = Math.max(highest, samples[index]);
    }
    painter.fillRect(column, 40 - highest * 40, 1, Math.max(1, (highest - lowest) * 40));
  }
}

function addElement(parent, tag, text) {
  const element = document.createElement(tag);
  if (text) { element.textContent = text; }
  parent.appendChild(element);
  return element;
}

// Plays clips one after the other with a short pause between them.
function playInARow(clips) {
  let startTime = getContext().currentTime + 0.05;
  for (const samples of clips) {
    createSource(samples).start(startTime);
    startTime += samples.length / __SAMPLE_RATE__ + 0.25;
  }
}

const decodedGroups = [];

function stopScene() {
  for (const source of sceneSources) { source.stop(); }
  sceneSources = [];
}

// Engine loop, shot, concrete hit 0.4 s later, then a second shot and a tank hit.
function playScene() {
  stopScene();
  const startTime = getContext().currentTime + 0.05;
  const schedule = (groupIndex, variation, offset, duration) => {
    const source = createSource(decodedGroups[groupIndex][variation], MIX_GAINS[groupIndex]);
    source.loop = duration !== undefined;
    source.start(startTime + offset);
    if (duration !== undefined) { source.stop(startTime + offset + duration); }
    sceneSources.push(source);
  };
  schedule(0, sceneEngine, 0.0, 5.0);
  schedule(1, 0, 0.8);
  schedule(2, 0, 1.2);
  schedule(1, 1, 2.6);
  schedule(3, 0, 3.0);
}

function stopEngine() {
  if (engineSource) { engineSource.stop(); engineSource = null; }
}

function startEngine(samples, pitch) {
  stopEngine();
  engineSource = createSource(samples);
  engineSource.loop = true;
  engineSource.playbackRate.value = pitch;
  engineSource.start();
}

// 2 s idle, accelerate, 3 s at full speed, brake, 2 s idle. Pitch and volume follow the smoothed speed ratio.
function drive(samples) {
  stopEngine();
  const accelerateAt = DRIVE.idleSeconds;
  const brakeAt = accelerateAt + DRIVE.riseSeconds + DRIVE.fullSeconds;
  const duration = brakeAt + DRIVE.fallSeconds + DRIVE.idleSeconds;
  const stepSeconds = 0.01;
  const pitchCurve = new Float32Array(Math.ceil(duration / stepSeconds));
  const volumeCurve = new Float32Array(pitchCurve.length);
  let speedRatio = 0;
  for (let index = 0; index < pitchCurve.length; index++) {
    const time = index * stepSeconds;
    const target = time >= accelerateAt && time < brakeAt ? 1 : 0;
    const smoothingSeconds = (target > speedRatio ? DRIVE.riseSeconds : DRIVE.fallSeconds) / Math.LN10;
    speedRatio += (target - speedRatio) * (1 - Math.exp(-stepSeconds / smoothingSeconds));
    pitchCurve[index] = DRIVE.idlePitch + (DRIVE.fullPitch - DRIVE.idlePitch) * speedRatio;
    volumeCurve[index] = Math.pow(10, DRIVE.idleVolumeDb * (1 - speedRatio) / 20);
  }
  engineSource = createSource(samples);
  engineSource.loop = true;
  const startTime = getContext().currentTime + 0.05;
  engineSource.playbackRate.setValueCurveAtTime(pitchCurve, startTime, duration);
  engineSource.volume.setValueCurveAtTime(volumeCurve, startTime, duration);
  engineSource.start(startTime);
  engineSource.stop(startTime + duration);
}

document.getElementById("scene").onclick = playScene;
document.getElementById("sceneStop").onclick = stopScene;

for (const group of SOUND_GROUPS) {
  const decodedClips = [];
  decodedGroups.push(decodedClips);
  const section = addElement(document.getElementById("sounds"), "section");
  addElement(section, "h2", group.title);
  let pitchSlider = null;
  if (group.isLoop) {
    const pitchLabel = addElement(section, "label", "Intonazione ");
    pitchSlider = addElement(pitchLabel, "input");
    pitchSlider.type = "range";
    pitchSlider.min = "0.80";
    pitchSlider.max = "1.20";
    pitchSlider.step = "0.01";
    pitchSlider.value = "1";
    const pitchValue = addElement(section, "span", "1.00");
    pitchSlider.oninput = () => {
      pitchValue.textContent = Number(pitchSlider.value).toFixed(2);
      if (engineSource) { engineSource.playbackRate.value = Number(pitchSlider.value); }
    };
  }
  group.clips.forEach((clip, clipIndex) => {
    const samples = decodeSamples(clip.data);
    decodedClips.push(samples);
    if (group.isLoop) {
      addElement(section, "h3", "Versione " + clip.label);
      addElement(section, "button", "Riproduci").onclick = () => startEngine(samples, Number(pitchSlider.value));
      addElement(section, "button", "Ferma").onclick = stopEngine;
      addElement(section, "button", "Guida").onclick = () => drive(samples);
      const choiceLabel = addElement(section, "label");
      const choice = addElement(choiceLabel, "input");
      choice.type = "radio";
      choice.name = "sceneEngine";
      choice.checked = clipIndex === 0;
      choice.onchange = () => { sceneEngine = clipIndex; };
      choiceLabel.append(" Usa nella scena");
    } else {
      addElement(section, "button", "Riproduci " + clip.name).onclick = () => createSource(samples).start();
    }
    drawWaveform(addElement(section, "canvas"), samples);
  });
  if (!group.isLoop) {
    addElement(section, "button", "Le 3 varianti di fila").onclick = () => playInARow(decodedClips);
  }
}
</script>
</body>
</html>
"""


def write_page(groups, mix_gains):
    group_texts = []
    for title, is_loop, clips in groups:
        clip_texts = ",".join('{name:"%s",label:"%s",data:"%s"}'
                              % (name, name.rsplit("_", 1)[-1], base64.b64encode(data).decode("ascii"))
                              for name, data in clips)
        group_texts.append('{title:"%s",isLoop:%s,clips:[%s]}' % (title, "true" if is_loop else "false", clip_texts))
    page = PAGE_TEMPLATE.replace("__SOUND_GROUPS__", "[" + ",".join(group_texts) + "]")
    page = page.replace("__MIX_GAINS__", json.dumps(mix_gains))
    page = page.replace("__DRIVE__", json.dumps({
        "idleSeconds": 2.0, "fullSeconds": 3.0, "riseSeconds": ENGINE_RISE_SECONDS,
        "fallSeconds": ENGINE_FALL_SECONDS, "idlePitch": ENGINE_IDLE_PITCH, "fullPitch": ENGINE_FULL_PITCH,
        "idleVolumeDb": ENGINE_IDLE_VOLUME_DB}))
    page = page.replace("__SAMPLE_RATE__", str(SAMPLE_RATE))
    PAGE_PATH.parent.mkdir(parents=True, exist_ok=True)
    PAGE_PATH.write_text(page, encoding="utf-8")


def main():
    # (page title, asset name, builder, is loop). The page's scene relies on this order.
    sound_set = (
        ("Motore (loop)", ENGINE_NAME, None, True),
        ("Sparo del cannone", "SW_TankFire", build_tank_fire, False),
        ("Proiettile su cemento", "SW_TankShellImpactWorld", build_impact_world, False),
        ("Carro armato colpito", "SW_TankShellImpactTank", build_impact_tank, False),
    )
    groups = []
    loudness = {}
    missed = []
    for title, base_name, builder, is_loop in sound_set:
        if is_loop:
            renders = [(f"{base_name}_{letter}", samples, noise_share, ENGINE_VERSIONS[letter]["rate"])
                       for letter, (samples, noise_share) in build_matched_engines().items()]
        else:
            renders = [(f"{base_name}_{variation:02d}", *builder(variation), None)
                       for variation in VARIATION_NUMBERS]
        clips = []
        levels = []
        for name, samples, noise_share, pulse_rate in renders:
            pcm = to_pcm(samples)
            data = wav_bytes(pcm)
            (AUDIO_DIR / (name + ".wav")).write_bytes(data)
            if is_loop:
                loudest, misses = measure_engine(name, pcm, noise_share, pulse_rate)
            else:
                loudest, misses = measure(name, pcm, noise_share)
            levels.append(loudest)
            missed += misses
            clips.append((name, data))
        loudness[base_name] = sum(levels) / len(levels)
        groups.append((title, is_loop, clips))

    gains_db = {name: MIX_TARGETS_DB[name] + loudness["SW_TankFire"] - level for name, level in loudness.items()}
    # A playback gain above 1 could clip, so the whole mix moves down if any sound needs a boost.
    headroom_db = max(0.0, max(gains_db.values()))
    mix = {name: round(decibels_to_gain(level - headroom_db), 4) for name, level in gains_db.items()}
    MIX_PATH.write_text(json.dumps(mix, indent=2) + "\n", encoding="utf-8")
    write_page(groups, [mix[base_name] for _, base_name, _, _ in sound_set])
    print("Playback gains:", mix)
    print("Missed targets:", missed or "none")
    print("Page:", PAGE_PATH)


if __name__ == "__main__":
    main()
