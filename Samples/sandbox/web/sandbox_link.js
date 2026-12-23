/*
	URL fragments for linking to the sandbox, with either a document or the name of an included example:

		#document=<base64url(deflate-raw(json))>
		#example=<name>

	The document fields are listed in 'encodeDocument()', where 'activeThemes' is a comma-separated list.
*/

const parameterName = 'document';
const exampleParameterName = 'example';
const formatVersion = 1;
const maxDecompressedSize = 16 * 1024 * 1024;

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

export function encodeExample(name) {
	return `#${exampleParameterName}=${encodeURIComponent(name)}`;
}

export function decodeExample(hash) {
	return getParameter(hash, exampleParameterName);
}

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

export async function decodeDocument(hash) {
	const value = getParameter(hash, parameterName);
	if (!value)
		return null;

	const jsonBytes = await pipeBytes(fromBase64Url(value), new DecompressionStream('deflate-raw'), maxDecompressedSize);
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
