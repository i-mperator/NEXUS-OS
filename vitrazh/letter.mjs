// Rebuild from the immutable template and the bundled function, never
// from the live DOM. The only variable content is a base64 NXV1 packet.
export function letterPage(template,program,packet) {
  const markup=JSON.stringify(template).replaceAll('<','\\u003c')
  if (!/^[A-Za-z0-9+/=]*$/.test(packet)) throw Error('packet')
  return template.replace('/*SCRIPT*/',()=>'('+String(program)+')('+markup+','+JSON.stringify(packet)+')')
}
