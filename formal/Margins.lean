import Bank12
import Bank24
import Transfer

namespace Peakfold
set_option maxHeartbeats 2000000
set_option maxRecDepth 8192

theorem Bank12.amplitude : ∀ h ∈ Bank12.phases, Screen 12 1099511627776 186499 0 h := by
  intro h hh
  simp only [Bank12.phases, List.mem_cons, List.not_mem_nil, or_false] at hh
  rcases hh with rfl | rfl | rfl | rfl
  · apply screen
      (a := [0, 0, 0, 0, 0, 0, 1099511627776, 0, 0, 0, 0, 0])
      (w := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    unfold ScreenCert Dual
    decide +kernel
  · apply screen
      (a := [-184104399, 5383190395, -20369558943, 50868964268, -113751873157, 317410706198, 985673857103, -177525528159, 76040541572, -33103819334, 11390890953, -1794101890])
      (w := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    unfold ScreenCert Dual
    decide +kernel
  · apply screen
      (a := [-1084133094, 11389817391, -37057504087, 88113662717, -199154161889, 688045378156, 688045378156, -199154161889, 88113662717, -37057504087, 11389817391, -1084133094])
      (w := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    unfold ScreenCert Dual
    decide +kernel
  · apply screen
      (a := [-1794101890, 11390890953, -33103819334, 76040541572, -177525528159, 985673857103, 317410706198, -113751873157, 50868964268, -20369558943, 5383190395, -184104399])
      (w := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    unfold ScreenCert Dual
    decide +kernel

theorem Bank12.chord : ∀ h ∈ Bank12.phases, Screen 12 1099511627776 100099 30199 h := by
  intro h hh
  simp only [Bank12.phases, List.mem_cons, List.not_mem_nil, or_false] at hh
  rcases hh with rfl | rfl | rfl | rfl
  · apply screen
      (a := [0, 0, 0, 0, 0, 0, 1099511627776, 0, 0, 0, 0, 0])
      (w := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    unfold ScreenCert Dual
    decide +kernel
  · apply screen
      (a := [0, 0, 0, 0, 0, 275009791152, 825029373455, 0, 0, 0, 0, 0])
      (w := [-184104399, 5014981597, -10155491350, 25542999971, -52510381865, -88162848655, 36829168203, -15704343098, 7802687173, -1794101890])
    unfold ScreenCert Dual
    decide +kernel
  · apply screen
      (a := [0, 0, 0, 0, 0, 550253059194, 550253059194, 0, 0, 0, 0, 0])
      (w := [-1084133094, 9221551203, -17530268587, 43831574340, -93960744622, -93960744622, 43831574340, -17530268587, 9221551203, -1084133094])
    unfold ScreenCert Dual
    decide +kernel
  · apply screen
      (a := [0, 0, 0, 0, 0, 825029373455, 275009791152, 0, 0, 0, 0, 0])
      (w := [-1794101890, 7802687173, -15704343098, 36829168203, -88162848655, -52510381865, 25542999971, -10155491350, 5014981597, -184104399])
    unfold ScreenCert Dual
    decide +kernel

theorem Bank24.amplitude : ∀ h ∈ Bank24.phases, Screen 24 30786325577728 230799 0 h := by
  intro h hh
  simp only [Bank24.phases, List.mem_cons, List.not_mem_nil, or_false] at hh
  rcases hh with rfl | rfl
  · apply screen
      (a := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 30786325577728, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
      (w := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    unfold ScreenCert Dual
    decide +kernel
  · apply screen
      (a := [-3645081132, 35521405164, -106581732096, 225528134608, -403296691224, 655422183752, -1007154108408, 1505525912548, -2252172184696, 3514826134260, -6284411357672, 19515346715088, 19515346715088, -6284411357672, 3514826134260, -2252172184696, 1505525912548, -1007154108408, 655422183752, -403296691224, 225528134608, -106581732096, 35521405164, -3645081132])
      (w := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    unfold ScreenCert Dual
    decide +kernel

theorem Bank24.chord : ∀ h ∈ Bank24.phases, Screen 24 30786325577728 100019 41699 h := by
  intro h hh
  simp only [Bank24.phases, List.mem_cons, List.not_mem_nil, or_false] at hh
  rcases hh with rfl | rfl
  · apply screen
      (a := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 30786325577728, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
      (w := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    unfold ScreenCert Dual
    decide +kernel
  · apply screen
      (a := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 15394909330192, 15394909330192, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
      (w := [-3645081132, 28231242900, -46474165164, 104348561380, -148125403300, 254822815772, -349383073564, 551936949648, -798915211836, 1365058760940, -2755378623956, -2755378623956, 1365058760940, -798915211836, 551936949648, -349383073564, 254822815772, -148125403300, 104348561380, -46474165164, 28231242900, -3645081132])
    unfold ScreenCert Dual
    decide +kernel

end Peakfold
