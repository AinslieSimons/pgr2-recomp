import { EngineSynth } from "./synth.js";
import { DetailedSynth } from "./synth2.js";

// outputs: 0 exhaust (the page adds the impulse response), 1 direct sounds, 2 the basic synth
class EngineProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.basic = new EngineSynth(sampleRate);
    this.detailed = new DetailedSynth(sampleRate);
    this.model = "detailed";
    this.port.onmessage = ({ data }) => {
      const { model, ...params } = data;
      if (model) this.model = model;
      this.basic.set(params);
      this.detailed.set(params);
    };
  }
  process(inputs, outputs) {
    if (this.model === "basic") this.basic.process(outputs[2][0]);
    else this.detailed.process(outputs[0][0], outputs[1][0]);
    return true;
  }
}
registerProcessor("engine-synth", EngineProcessor);
