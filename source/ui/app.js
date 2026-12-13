import { setUpMidiLearn } from "./midi.js";
import { build } from "./capsule.js";

// The framework's page: heading, scaling, MIDI learn and the frame handshake. The capsule's
// controls come from its ui/capsule.js (source/capsules/<name>/ui/).
const data = window.__JUCE__.initialisationData;
// The product name comes from the build (CMakeLists.txt PRODUCT_NAME).
document.title = document.getElementById("product").textContent = data.productName?.[0] ?? "";
const panel = document.getElementById("controls");
build(panel, data);

// The page is drawn at a fixed design size and scaled to fit the (resizable) window.
{
  const fit = () => {
    const style = getComputedStyle(document.body);
    const width = parseFloat(style.getPropertyValue("--design-w")), height = parseFloat(style.getPropertyValue("--design-h"));
    document.documentElement.style.setProperty("--scale", String(Math.min(window.innerWidth / width, window.innerHeight / height)));
  };
  window.addEventListener("resize", fit);
  fit();
}

// Right-click any control to MIDI learn it (midi.js).
setUpMidiLearn();

// The plugin sends parameter values a frame at a time and waits for the page to have handled
// each before sending the next (WebParameterSync.h), so a burst of MIDI never piles up
// between them. The frame mark comes after the frame's values, so they have been handled.
window.__JUCE__.backend.addEventListener("pluginFrame", () =>
  window.__JUCE__.backend.emitEvent("pluginFrameHandled", {}));
