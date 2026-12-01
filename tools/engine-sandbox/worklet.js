import { EngineSynth } from "./synth.js";

class EngineProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.synth = new EngineSynth(sampleRate);
    this.port.onmessage = (e) => this.synth.set(e.data);
  }
  process(inputs, outputs) {
    const channels = outputs[0];
    this.synth.process(channels[0]);
    for (let i = 1; i < channels.length; i++) channels[i].set(channels[0]);
    return true;
  }
}
registerProcessor("engine-synth", EngineProcessor);
