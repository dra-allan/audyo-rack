"""Generate the resolution-independent knob SVG definitions. Redirect stdout to an SVG file.
Replace the hidden knob SVG in DrenchVMR.final.html with this output.
"""
import math
palettes={
 'graphite':('#626b73','#30383f','#171d23'),
 'silver':('#dce2e7','#87929b','#47515a'),
 'brass':('#dfc48b','#9e7944','#514127'),
 'blue':('#91b3c7','#456c86','#243b4d'),
 'teal':('#86b6ae','#457a74','#253f3d'),
 'red':('#c99588','#87564c','#482d2b'),
 'ivory':('#eee4c7','#b3a78a','#625b49')}
defs=['<svg xmlns="http://www.w3.org/2000/svg" width="0" height="0" aria-hidden="true" style="position:absolute;pointer-events:none"><defs>',
'<radialGradient id="kn-shadow"><stop stop-color="#000" stop-opacity=".7"/><stop offset=".7" stop-color="#000" stop-opacity=".44"/><stop offset="1" stop-color="#000" stop-opacity="0"/></radialGradient>',
'<linearGradient id="kn-side" x1="0" y1="0" x2="1" y2=".15"><stop stop-color="#13191e"/><stop offset=".16" stop-color="#56616a"/><stop offset=".31" stop-color="#2b343c"/><stop offset=".52" stop-color="#10151a"/><stop offset=".75" stop-color="#3b454e"/><stop offset=".91" stop-color="#20272e"/><stop offset="1" stop-color="#101419"/></linearGradient>',
'<linearGradient id="kn-rim" x1="0" y1="0" x2=".8" y2="1"><stop stop-color="#e2e7eb"/><stop offset=".18" stop-color="#85919a"/><stop offset=".39" stop-color="#424b53"/><stop offset=".62" stop-color="#13191f"/><stop offset=".83" stop-color="#737f88"/><stop offset="1" stop-color="#262e35"/></linearGradient>',
'<clipPath id="kn-face-clip"><ellipse cx="128" cy="128" rx="60" ry="52.5"/></clipPath>']
for name,(hi,mid,lo) in palettes.items():
 defs.append(f'<linearGradient id="kn-face-{name}" x1="0" y1="0" x2=".85" y2="1"><stop stop-color="{hi}"/><stop offset=".29" stop-color="{mid}"/><stop offset=".46" stop-color="{hi}"/><stop offset=".69" stop-color="{mid}"/><stop offset="1" stop-color="{lo}"/></linearGradient>')
 defs.append(f'<symbol id="knob-render-{name}" viewBox="0 0 256 256">')
 defs.append('<ellipse cx="134" cy="150" rx="103" ry="87" fill="url(#kn-shadow)"/>')
 defs.append('<ellipse cx="128" cy="145" rx="87" ry="76" fill="#11171c" stroke="#070a0d" stroke-width="2"/><ellipse cx="128" cy="142" rx="84" ry="73.5" fill="url(#kn-rim)"/>')
 defs.append('<path d="M44 128 A84 73.5 0 0 0 212 128 L212 142 A84 73.5 0 0 1 44 142 Z" fill="url(#kn-side)"/>')
 # Machining grooves follow the cylindrical skirt.
 for j in range(83):
  a=math.pi*j/82
  x=128+83*math.cos(a); y=128+72.6*math.sin(a)
  defs.append(f'<path d="M{x:.2f} {y:.2f}v13" stroke="{("#a7b3bb" if j%2 else "#070b10")}" stroke-opacity="{(".27" if j%2 else ".76")}" stroke-width="1.15"/>')
 defs.append('<ellipse cx="128" cy="128" rx="84" ry="73.5" fill="url(#kn-rim)" stroke="#151b20" stroke-width="1.5"/><ellipse cx="128" cy="128" rx="69" ry="60.4" fill="#1a2025" stroke="#a6b0b8" stroke-opacity=".5" stroke-width="1.1"/>')
 defs.append(f'<ellipse cx="128" cy="128" rx="63" ry="55.2" fill="url(#kn-face-{name})" stroke="#bbc4ca" stroke-opacity=".48" stroke-width="1.1"/>')
 defs.append('<g clip-path="url(#kn-face-clip)" opacity=".13">')
 for j in range(90):
  y=75+j*1.2
  defs.append(f'<path d="M60 {y:.1f}h136" stroke="{("#e2e8ed" if j%3 else "#10151a")}" stroke-width=".45"/>')
 defs.append('</g><ellipse cx="128" cy="128" rx="60" ry="52.5" fill="none" stroke="#10161b" stroke-opacity=".55" stroke-width="1"/></symbol>')
defs.append('</defs></svg>')
print('\n'.join(defs).replace('><', '>\n<'))
