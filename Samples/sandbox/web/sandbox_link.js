/*
	Encodes sandbox documents into URL fragments, used both for share links and for linking to the sandbox from other
	pages, such as from examples in the documentation.

	Format: '#document=' + base64url(deflate-raw(JSON.stringify({ v: 1, rml, ... }))), with the following optional fields:
		rcss: Style sheet to inject into the document.
		overrideFontFamily: Set to false to use the fonts of the document, enabled by default.
		activeThemes: Comma-separated list of themes.
		dpRatio: Density-independent pixel ratio, given as a string.

	Links can alternatively refer to one of the examples included in the sandbox, as '#example=<name>'.
*/

const parameterName = 'document';
const exampleParameterName = 'example';
const formatVersion = 1;
// Short links can decompress to very large documents, limit them so that they can't exhaust the memory of the browser.
const maxDocumentSize = 16 * 1024 * 1024;

async function pipeBytes(bytes, transformStream, maxSize = Infinity) {
	const reader = new Blob([bytes]).stream().pipeThrough(transformStream).getReader();
	const chunks = [];
	let size = 0;
	for (;;) {
		const { done, value } = await reader.read();
		if (done)
			break;
		size += value.length;
		if (size > maxSize) {
			reader.cancel();
			throw new Error('The document is too large.');
		}
		chunks.push(value);
	}
	return new Uint8Array(await new Blob(chunks).arrayBuffer());
}

function toBase64Url(bytes) {
	let binary = '';
	for (const byte of bytes)
		binary += String.fromCharCode(byte);
	return btoa(binary).replaceAll('+', '-').replaceAll('/', '_').replace(/=+$/, '');
}

function fromBase64Url(text) {
	const binary = atob(text.replaceAll('-', '+').replaceAll('_', '/'));
	return Uint8Array.from(binary, (c) => c.charCodeAt(0));
}

function getParameter(hash, name) {
	return new URLSearchParams(hash.replace(/^#/, '')).get(name);
}

/** Returns the URL fragment for one of the examples included in the sandbox. */
export function encodeExample(name) {
	return `#${exampleParameterName}=${encodeURIComponent(name)}`;
}

/** Returns the name of the example in the given URL fragment, or null if there is none. */
export function decodeExample(hash) {
	return getParameter(hash, exampleParameterName);
}

/** Returns the URL fragment encoding the given RML source, and optionally the fields described above. */
export async function encodeDocument({ rml, rcss = null, overrideFontFamily = true, activeThemes = '', dpRatio = '' }) {
	const data = { v: formatVersion, rml };
	if (rcss !== null)
		data.rcss = rcss;
	if (!overrideFontFamily)
		data.overrideFontFamily = false;
	if (activeThemes)
		data.activeThemes = activeThemes;
	if (dpRatio)
		data.dpRatio = dpRatio;

	const jsonBytes = new TextEncoder().encode(JSON.stringify(data));
	const compressed = await pipeBytes(jsonBytes, new CompressionStream('deflate-raw'));
	return `#${parameterName}=${toBase64Url(compressed)}`;
}

/** Returns the document with all of its fields in the given URL fragment, or null if there is none. Throws on invalid data. */
export async function decodeDocument(hash) {
	const value = getParameter(hash, parameterName);
	if (!value)
		return null;

	const jsonBytes = await pipeBytes(fromBase64Url(value), new DecompressionStream('deflate-raw'), maxDocumentSize);
	const data = JSON.parse(new TextDecoder().decode(jsonBytes));
	if (data.v !== formatVersion || typeof data.rml !== 'string')
		throw new Error('Unsupported document format.');

	const getString = (field, defaultValue) => (typeof field === 'string' ? field : defaultValue);
	return {
		rml: data.rml,
		rcss: getString(data.rcss, null),
		overrideFontFamily: data.overrideFontFamily !== false,
		activeThemes: getString(data.activeThemes, ''),
		dpRatio: getString(data.dpRatio, ''),
	};
}
