#pragma once
#include "p6/P6Arpeggiator.h"
#include "p6/P6ArpCharacter.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace p6 {

// Operates only on audible ARP events. No generated pitch feeds the chord detector.
class P6ArpHarmony {
public:
    // 24 pulses per quarter represents every supported division exactly.
    // Styles: Original, Flow, Pulse, Noir. Key 0 is auto, 1..24 major/minor.
    void configure(int style, int key, int length) noexcept {
        style_ = std::clamp(style,0,3);
        manual_ = std::clamp(key,0,24)-1;
        bars_ = 2u << std::clamp(length,0,2);
    }
    void cancelResolution() noexcept { pending_ = -1; }
    void locate(unsigned pulse) noexcept { pulse_ = pulse % 768u; }
    void advance(unsigned pulses) noexcept { locate(pulse_+pulses); }
    double contour() const noexcept {
        if (!style_) return 1;
        const double x = double(pulse_ % (96u*bars_))/(96u*bars_);
        // Leave space at both ends. Peak three quarters through the phrase.
        return x < .75 ? .18 + .82*x/.75 : 4*(1-x);
    }
    double velocityScale() const noexcept {
        if (!style_ || amount_==0) return 1;
        const bool down = pulse_%24u==0;
        const double accent = style_==2 ? (down ? .13 : -.23)
            : style_==1 ? (down ? .03 : -.09) : (down ? -.06 : .04);
        return 1 + amount_*(accent + .14*(contour()-.5));
    }
    void setAmount(double value) noexcept {
        const double next = std::isfinite(value) ? std::clamp(value,0.0,1.0) : 0.0;
        if (next == 0 && amount_ != 0) clearHarmony();
        amount_ = next;
    }
    void restart() noexcept {
        pulse_ = 0;
        clearHarmony();
    }
    int key() const noexcept { return manual_ >= 0 ? manual_ : key_; } // 0..11 major, 12..23 minor, -1 unknown

    int play(int original, const P6Arpeggiator& arp, const P6ArpCharacter& rhythm) noexcept {
        if (amount_ == 0) return original;
        const auto chord = arp.analyzeChord();
        const unsigned mask = arp.pitchMask();
        if (chord.count && mask != lastMask_) learn(mask,chord);
        const auto beat = phase_++ % 8;
        int pitch = original;
        // Pulse alternates registers on accented beats in the build.
        if (style_==2 && pulse_%48u==24 && amount_*contour()>.35 && original<=115)
            pitch += 12;
        if (pending_ >= 0) {
            pitch = original;
            // If the player changed harmony, land on an actual input pitch class.
            if (original != pending_ || mask != pendingMask_)
                pitch = nearest(mask,previous_,original);
            pending_ = -1;
        } else if (style_ && amount_ >= .25 && chord.count &&
                   pulse_ % (96u*bars_) >= 96u*bars_-24u) {
            const int tonic=key()%12;
            const int pc=(mask & bit(tonic)) ? tonic : chord.bass%12;
            const int anchor=previous_>=0 ? previous_ : original;
            pitch=pc;
            for (int n=pc; n<=127; n+=12)
                if (std::abs(n-anchor)<std::abs(pitch-anchor)) pitch=n;
        } else if (chord.count && (beat & 1u)) {
            // Nested phrase densities. The last upbeat receives the first ornament.
            constexpr unsigned rank[] = {2,1,3,0};
            // Spread each quarter of the control over 32 repeatable phrases.
            const unsigned fraction = (15u + 13u*((phase_-1)/8)) % 32u;
            const double threshold = (32*rank[beat/2]+fraction+.5)/128.0;
            auto gates = rhythm;
            if (amount_*contour() >= threshold && gates.next().play) {
                // Preview without advancing Assign, Random or the live gate stream.
                auto preview = arp;
                if (const auto target = preview.next()) {
                    const int approach = choose(target->note,mask,beat);
                    if (approach >= 0) {
                        pendingMask_ = mask;
                        pending_ = target->note;
                        pitch = approach;
                    }
                }
            }
        }
        previous_ = pitch;
        return pitch;
    }

private:
    void clearHarmony() noexcept {
        previous_ = pending_ = key_ = -1;
        phase_ = lastMask_ = 0;
        evidence_.fill(0);
    }
    static unsigned bit(int n) noexcept { return 1u << (n%12); }
    static unsigned scale(int key) noexcept {
        constexpr unsigned major = 0xab5, minor = 0x5ad;
        unsigned m = (key < 12 ? major : minor) << (key%12);
        return (m | (m>>12)) & 0xfff;
    }
    void learn(unsigned mask, const ChordAnalysis& chord) noexcept {
        // Decay once per distinct chord, independent of tempo and duration.
        lastMask_ = mask;
        int best = -1;
        for (int k=0; k<24; ++k) {
            int score = -5 * std::popcount(mask & ~scale(k));
            for (std::size_t i=0; i<chord.count; ++i) {
                const auto c = chord.matches[i];
                if (c.root == k%12) score += 3 + (chord.bass%12 == c.root);
                if (c.quality == ChordQuality::Dominant7 && c.root == (k+7)%12)
                    score += k < 12 ? 6 : 7; // Allow the raised leading tone in minor.
            }
            evidence_[k] = .65*evidence_[k] + score;
            if (best < 0 || evidence_[k] > evidence_[best]) best=k;
        }
        key_=best;
    }
    static int nearest(unsigned mask,int from,int fallback) noexcept {
        int best=fallback;
        for (int n=std::max(0,from-6); n<=std::min(127,from+6); ++n)
            if ((mask & bit(n)) && std::abs(n-from)<std::abs(best-from)) best=n;
        return best;
    }
    int choose(int target,unsigned mask,unsigned beat) const noexcept {
        const unsigned tonal = scale(key());
        const bool chromatic = style_==3 || (style_!=1 && amount_*contour() >= (beat==7 ? .60 : .85));
        int best=-1, cost=10000;
        for (int offset : {-2,-1,1,2}) {
            const int n=target+offset;
            if (n<0 || n>127 || (mask & bit(n))) continue;
            const bool inside = (tonal & bit(n)) != 0;
            if (!inside && !chromatic) continue;
            // Prefer passing motion between anchors, then short approaches.
            const int distance = std::abs(n-previous_);
            const int penalty = chromatic ? 10*(std::abs(offset)-1) : 0;
            const int direction = style_==3 && ((offset>0) != (pulse_%96u<48)) ? 14 : 0;
            const int value = distance + penalty + direction + (n==previous_ ? 4 : 0);
            if (value<cost) { cost=value; best=n; }
        }
        return best;
    }
    int style_{}, manual_{-1};
    unsigned bars_{4}, pulse_{};
    double amount_{};
    std::array<double,24> evidence_{};
    unsigned phase_{}, lastMask_{}, pendingMask_{};
    int previous_{-1}, pending_{-1}, key_{-1};
};
}
