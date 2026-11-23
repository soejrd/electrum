const pad = await eda.pcb_PrimitivePad.get('19a707022a75ccc8e7');
if (!pad) return { error: 'not found' };
return {
  id: pad.getState_PrimitiveId(),
  num: pad.getState_PadNumber(),
  net: pad.getState_Net(),
  layer: pad.getState_Layer(),
  x: pad.getState_X(), y: pad.getState_Y(),
  rotation: pad.getState_Rotation(),
  pad: pad.getState_Pad(),
  hole: pad.getState_Hole(),
  padType: pad.getState_PadType(),
  metallization: pad.getState_Metallization(),
  heatWelding: pad.getState_HeatWelding(),
  holeOffsetX: pad.getState_HoleOffsetX(),
  holeOffsetY: pad.getState_HoleOffsetY(),
};
