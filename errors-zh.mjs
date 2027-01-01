// Chinese text for every message converter.mjs and zip.mjs can throw.
const messages = {
  'This save file is damaged. Copy it from the console again. If you use FTP, set the transfer type to Binary first.':
    '存档文件已损坏，请从主机重新复制。如果使用 FTP，请先将传输类型设为“二进制”（Binary）。',
  'Select an original Xbox 360 CON save, not an extracted save.bin or a PC save ZIP.':
    '请选择 Xbox 360 原始 CON 存档，不要选择解包后的 save.bin 或 PC 存档 ZIP。',
  'This is not a saved-game package (DLC and profiles are not supported).': '这不是游戏存档（不支持 DLC 和玩家档案）。',
  'This save belongs to a different game. Select a Lost Odyssey save.': '这是其他游戏的存档，请选择《失落的奥德赛》的存档。',
  'Unsupported console save header.': '不支持这种主机存档文件头。',
  'Only single-file STFS saves are supported.': '只支持单文件的 STFS 存档。',
  'Unsupported STFS volume descriptor.': '不支持这种 STFS 卷描述符。',
  'The save has an unsupported or excessive block/directory count.': '存档的数据块或目录数量异常，无法转换。',
  'Save block is outside the volume.': '存档数据块超出范围。',
  'Invalid save block-chain length.': '存档数据块链的长度无效。',
  'Save contains a cyclic or overlapping block chain.': '存档数据块链存在循环或重叠。',
  'Save refers to an unallocated block.': '存档引用了未分配的数据块。',
  'Save block chain exceeds its declared length.': '存档数据块链超出声明的长度。',
  'This save layout is not supported: expected one save.bin file.': '不支持这种存档结构：应只包含一个 save.bin 文件。',
  'This save layout is not supported: expected save.bin in the package root.': '不支持这种存档结构：save.bin 应位于根目录。',
  'This Lost Odyssey payload size or block count has not been verified.': '这种存档的大小或数据块数量未经验证，无法转换。',
  'This internal save format has not been verified. The save was not changed.': '这种存档内部格式未经验证，无法转换。原存档没有改动。',
  'Save display name is not terminated.': '存档名称格式错误。',
  'Invalid save thumbnail size.': '存档缩略图的大小无效。',
  'The save thumbnail is not a supported PNG.': '存档缩略图不是受支持的 PNG。',
  'Select a nonempty file up to 16 MiB.': '请选择不超过 16 MiB 的非空文件。',
  'Choose a save slot from 01 to 30.': '请选择 01 到 30 之间的存档槽位。',
  'Secure browser APIs are unavailable. Open this page over HTTPS in a current browser.':
    '浏览器缺少所需的安全功能，请用新版浏览器通过 HTTPS 打开本页。',
  'This browser cannot unzip this file. Extract the ZIP first and select the original console save.':
    '此浏览器无法解压该文件。请先解压 ZIP，再选择原始主机存档。',
  'ZIP expands beyond its declared size or the conversion limit.': 'ZIP 解压后超出声明的大小或转换上限。',
  'ZIP entry has an incorrect uncompressed size.': 'ZIP 内文件解压后的大小不符。',
  'ZIP is truncated or too large.': 'ZIP 不完整或过大。',
  'ZIP end record is missing.': 'ZIP 缺少结尾记录。',
  'Split ZIP archives are not supported.': '不支持分卷 ZIP。',
  'ZIP64, empty or oversized ZIP directories are not supported.': '不支持 ZIP64，也不支持目录为空或过大的 ZIP。',
  'Invalid ZIP directory entry.': 'ZIP 目录项无效。',
  'Invalid ZIP filename length.': 'ZIP 内文件名的长度无效。',
  'Encrypted or split ZIP archives are not supported.': '不支持加密或分卷的 ZIP。',
  'Unsafe ZIP filename.': 'ZIP 内含有不安全的文件名。',
  'ZIP contains duplicate filenames.': 'ZIP 内有重复的文件名。',
  'ZIP entry exceeds the conversion size limit.': 'ZIP 内的文件超过转换大小上限。',
  'ZIP compression is unsupported. Extract it first and select the console save.':
    '不支持这种 ZIP 压缩方式。请先解压，再选择主机存档。',
  'ZIP directory length is inconsistent.': 'ZIP 目录长度不一致。',
  'ZIP must contain exactly one console save. Extract it and select one save at a time.':
    'ZIP 内只能有一个主机存档。请解压后每次选择一个。',
  'Invalid ZIP local header.': 'ZIP 本地文件头无效。',
  'ZIP local header disagrees with its directory.': 'ZIP 本地文件头与目录不一致。',
  'ZIP filenames disagree.': 'ZIP 内的文件名不一致。',
  'ZIP local sizes or checksum disagree.': 'ZIP 内文件的大小或校验值不一致。',
  'ZIP size or CRC-32 check failed.': 'ZIP 大小或 CRC-32 校验失败。',
};
const unzip = 'Could not decompress ZIP: ';

// Messages from the browser itself stay as they are.
export function errorZh(message) {
  if (message.startsWith(unzip)) return `无法解压 ZIP：${errorZh(message.slice(unzip.length))}`;
  return messages[message] ?? message;
}
