api.registerCommand({
  id: 'stats',
  label: 'Show reading time & stats',
  run: function (note) {
    if (!note) { api.toast('Open a note first.'); return; }
    var text = note.content || '';
    var words = (text.match(/\S+/g) || []).length;
    var mins = Math.max(1, Math.ceil(words / 200));
    var headings = (text.match(/^#{1,6}\s+/gm) || []).length;
    var links = (text.match(/\[\[[^\]]+\]\]/g) || []).length;
    api.toast(words + ' words · ' + headings + ' headings · ' + links + ' links · ~' + mins + ' min read');
  }
});

api.registerCommand({
  id: 'toc',
  label: 'Insert table of contents',
  run: function (note) {
    if (!note) { api.toast('Open a note first.'); return; }
    var lines = (note.content || '').split(/\r?\n/);
    var items = [];
    for (var i = 0; i < lines.length; i++) {
      var m = lines[i].match(/^(#{1,4})\s+(.+)$/);
      if (m) {
        var indent = '';
        for (var k = 1; k < m[1].length; k++) indent += '  ';
        items.push(indent + '- ' + m[2].trim());
      }
    }
    if (!items.length) { api.toast('No headings found in this note.'); return; }
    api.insertText('## Table of Contents\n\n' + items.join('\n') + '\n\n');
    api.toast('Inserted table of contents (' + items.length + ' headings)');
  }
});
