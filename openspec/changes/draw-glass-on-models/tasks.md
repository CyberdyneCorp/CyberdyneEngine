## 1. Import

- [x] `BLEND` and `KHR_materials_transmission` in a record of their own version; FBX and OBJ opacity
- [x] What was cooked before is read as solid, and what is not see-through cooks as before

## 2. Drawing

- [x] Blended and glass pipelines in `model_surface`, rigid and skinned, one side and two
- [x] Back to front whatever the material; no transparent draws merged
- [x] Fog, lights, bounced light, sky; shadows of what is half opaque
- [x] The outline of a selected pane; the bounced light goes by glass

## 3. Tests and records

- [x] The material on a card, the world's panes, the packaged game against the viewport, the order, the cook
- [x] Faults put back and caught, costs, pictures
- [x] Guides and coverage notes

## 4. Not done here

- [ ] See-through material graphs made in the editor
- [ ] Metal and D3D12
- [ ] Refraction, and the scene in the glass's reflection
