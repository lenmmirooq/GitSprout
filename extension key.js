export class FileExtensionKey {
    constructor(options = {}) {
        this.maxVisible = options.maxVisible ?? 14;
        this.x = options.x ?? 20;
        this.y = options.y ?? 20;
        this.rowHeight = 22;
        this.width = 185;
        this.hoveredExt = null;
        this.bounds = [];

        // Curated high-contrast palette for common languages & files
        this.palette = {
            '.swift': '#F05138',
            '.c': '#555555',
            '.cpp': '#F34B7D',
            '.h': '#A074C4',
            '.m': '#438EFF',
            '.mm': '#68A063',
            '.js': '#F7DF1E',
            '.ts': '#3178C6',
            '.py': '#3776AB',
            '.go': '#00ADD8',
            '.rs': '#DEA584',
            '.php': '#777BB4',
            '.html': '#E34F26',
            '.css': '#1572B6',
            '.json': '#A3BE8C',
            '.md': '#88C0D0',
            '.sh': '#89E051',
            '.yml': '#CB171E',
            'Makefile': '#427819',
            'Dockerfile': '#2496ED',
            '(no ext)': '#94A3B8'
        };
    }

    /**
     * Extracts extension or special filename (e.g., Makefile, Dockerfile).
     */
    extractExtension(filePath) {
        const baseName = filePath.split('/').pop() || '';
        if (baseName === 'Makefile' || baseName === 'Dockerfile' || baseName === 'LICENSE') {
            return baseName;
        }
        const dotIndex = baseName.lastIndexOf('.');
        if (dotIndex <= 0) {
            return '(no ext)';
        }
        return baseName.slice(dotIndex).toLowerCase();
    }

    /**
     * Returns a curated color or a deterministic pastel/vibrant HSL fallback.
     */
    getColor(ext) {
        if (this.palette[ext]) {
            return this.palette[ext];
        }
        let hash = 0;
        for (let i = 0; i < ext.length; i++) {
            hash = ext.charCodeAt(i) + ((hash << 5) - hash);
        }
        const hue = Math.abs(hash) % 360;
        return `hsl(${hue}, 76%, 64%)`;
    }

    /**
     * Tracks pointer coordinates to highlight matching file nodes on hover.
     */
    handlePointerMove(mouseX, mouseY) {
        this.hoveredExt = null;
        for (const item of this.bounds) {
            if (
                mouseX >= item.x &&
                mouseX <= item.x + item.w &&
                mouseY >= item.y &&
                mouseY <= item.y + item.h
            ) {
                this.hoveredExt = item.ext;
                break;
            }
        }
        return this.hoveredExt;
    }

    /**
     * Renders the sorted extension key from an active Map/Array of file nodes.
     */
    draw(ctx, activeFiles) {
        const counts = new Map();
        for (const file of activeFiles) {
            const ext = this.extractExtension(file.path || file.name || '');
            counts.set(ext, (counts.get(ext) || 0) + 1);
        }

        if (counts.size === 0) return;

        // Sort descending by active file count
        const sorted = Array.from(counts.entries()).sort((a, b) => b[1] - a[1]);
        const visible = sorted.slice(0, this.maxVisible);
        const overflowCount = sorted.length - visible.length;

        const totalRows = visible.length + (overflowCount > 0 ? 1 : 0);
        const panelHeight = 32 + totalRows * this.rowHeight + 8;

        ctx.save();

        // 1. Sleek frosted dark backdrop
        ctx.fillStyle = 'rgba(11, 15, 25, 0.72)';
        ctx.strokeStyle = 'rgba(148, 163, 184, 0.16)';
        ctx.lineWidth = 1;
        this.#roundRect(ctx, this.x, this.y, this.width, panelHeight, 10);
        ctx.fill();
        ctx.stroke();

        // 2. Subtle header label
        ctx.font = '600 10px ui-monospace, SFMono-Regular, Menlo, monospace';
        ctx.fillStyle = '#64748B';
        ctx.textAlign = 'left';
        ctx.textBaseline = 'middle';
        ctx.fillText('FILE TYPES', this.x + 12, this.y + 16);

        ctx.textAlign = 'right';
        ctx.fillText(`${activeFiles.length}`, this.x + this.width - 12, this.y + 16);

        // 3. Render sorted extension rows
        this.bounds = [];
        let cursorY = this.y + 32;

        for (const [ext, count] of visible) {
            const color = this.getColor(ext);
            const isHovered = this.hoveredExt === ext;
            const isDimmed = this.hoveredExt !== null && !isHovered;

            this.bounds.push({
                ext,
                x: this.x + 6,
                y: cursorY,
                w: this.width - 12,
                h: this.rowHeight
            });

            ctx.globalAlpha = isDimmed ? 0.35 : 1.0;

            // Hover pill highlight
            if (isHovered) {
                ctx.fillStyle = 'rgba(255, 255, 255, 0.08)';
                this.#roundRect(ctx, this.x + 6, cursorY, this.width - 12, this.rowHeight - 2, 5);
                ctx.fill();
            }

            const centerY = cursorY + (this.rowHeight - 2) / 2;

            // Glowing color dot
            ctx.beginPath();
            ctx.arc(this.x + 16, centerY, 4.5, 0, Math.PI * 2);
            ctx.fillStyle = color;
            ctx.shadowColor = color;
            ctx.shadowBlur = isHovered ? 10 : 5;
            ctx.fill();
            ctx.shadowBlur = 0;

            // Extension label
            ctx.font = '500 12px ui-monospace, SFMono-Regular, Menlo, monospace';
            ctx.fillStyle = isHovered ? '#FFFFFF' : '#E2E8F0';
            ctx.textAlign = 'left';
            ctx.fillText(ext, this.x + 28, centerY);

            // File count badge
            ctx.font = '400 11px ui-monospace, SFMono-Regular, Menlo, monospace';
            ctx.fillStyle = '#94A3B8';
            ctx.textAlign = 'right';
            ctx.fillText(count.toLocaleString(), this.x + this.width - 12, centerY);

            cursorY += this.rowHeight;
        }

        // 4. Overflow summary row
        if (overflowCount > 0) {
            ctx.globalAlpha = 0.7;
            ctx.font = 'italic 11px system-ui, -apple-system, sans-serif';
            ctx.fillStyle = '#64748B';
            ctx.textAlign = 'left';
            ctx.fillText(`+ ${overflowCount} more types`, this.x + 14, cursorY + 9);
        }

        ctx.restore();
    }

    #roundRect(ctx, x, y, w, h, r) {
        ctx.beginPath();
        ctx.moveTo(x + r, y);
        ctx.arcTo(x + w, y, x + w, y + h, r);
        ctx.arcTo(x + w, y + h, x, y + h, r);
        ctx.arcTo(x, y + h, x, y, r);
        ctx.arcTo(x, y, x + w, y, r);
        ctx.closePath();
    }
}
