export class ContributorAvatar {
    constructor(name, x, y) {
        this.name = name;
        this.x = x;
        this.y = y;
        this.vx = 0;
        this.vy = 0;

        // Deterministic vibrant HSL color from contributor name
        this.color = this.#generateColor(name);
        this.radius = 12;

        // Movement & state
        this.targetX = x;
        this.targetY = y;
        this.state = 'IDLE'; // 'MOVING' | 'ACTING' | 'IDLE'
        this.idleTimer = 0;
        this.alpha = 1.0;

        // Action beam state
        this.activeBeam = null; // { targetX, targetY, actionType, progress }
        this.trail = [];
    }

    #generateColor(str) {
        let hash = 0;
        for (let i = 0; i < str.length; i++) {
            hash = str.charCodeAt(i) + ((hash << 5) - hash);
        }
        const hue = Math.abs(hash) % 360;
        return `hsl(${hue}, 82%, 62%)`;
    }

    /**
     * Assigns a file node target and commit action ('A' = Add, 'M' = Modify, 'D' = Delete)
     */
    assignAction(fileNode, actionType = 'M') {
        // Hover at a slight orbital offset around the target file
        const angle = Math.atan2(this.y - fileNode.y, this.x - fileNode.x);
        const hoverDistance = 42;

        this.targetX = fileNode.x + Math.cos(angle) * hoverDistance;
        this.targetY = fileNode.y + Math.sin(angle) * hoverDistance;
        this.state = 'MOVING';
        this.idleTimer = 0;
        this.alpha = 1.0;

        this.activeBeam = {
            node: fileNode,
            type: actionType,
            progress: 0,
            duration: 0.45 // seconds
        };
    }

    update(dt) {
        // 1. Record motion trail
        this.trail.push({ x: this.x, y: this.y, alpha: 0.4 });
        if (this.trail.length > 10) this.trail.shift();
        this.trail.forEach(p => (p.alpha *= 0.88));

        // 2. Smooth arrival steering toward target
        const dx = this.targetX - this.x;
        const dy = this.targetY - this.y;
        const dist = Math.hypot(dx, dy);

        const maxSpeed = 340;
        const slowingRadius = 70;

        if (dist > 2) {
            const desiredSpeed = dist < slowingRadius
                ? maxSpeed * (dist / slowingRadius)
                : maxSpeed;

            const desiredVx = (dx / dist) * desiredSpeed;
            const desiredVy = (dy / dist) * desiredSpeed;

            // Spring-damped steering force
            const steerFactor = Math.min(1, dt * 10);
            this.vx += (desiredVx - this.vx) * steerFactor;
            this.vy += (desiredVy - this.vy) * steerFactor;
        } else {
            this.vx *= 0.8;
            this.vy *= 0.8;
            if (this.state === 'MOVING') {
                this.state = 'ACTING';
            }
        }

        // Gentle orbital drift when idle
        if (this.state === 'IDLE') {
            this.idleTimer += dt;
            this.vx += Math.cos(this.idleTimer * 1.5) * 4 * dt;
            this.vy += Math.sin(this.idleTimer * 1.5) * 4 * dt;

            // Fade out after 6 seconds of inactivity
            if (this.idleTimer > 6) {
                this.alpha = Math.max(0, this.alpha - dt * 0.6);
            }
        }

        this.x += this.vx * dt;
        this.y += this.vy * dt;

        // 3. Update commit action beam once in range
        if (this.activeBeam && dist < 85) {
            this.activeBeam.progress += dt / this.activeBeam.duration;
            if (this.activeBeam.progress >= 1) {
                this.activeBeam = null;
                this.state = 'IDLE';
            }
        }
    }

    draw(ctx) {
        if (this.alpha <= 0.01) return;

        ctx.save();
        ctx.globalAlpha = this.alpha;

        // 1. Draw movement trail
        for (let i = 0; i < this.trail.length; i++) {
            const pt = this.trail[i];
            ctx.beginPath();
            ctx.arc(pt.x, pt.y, this.radius * (i / this.trail.length) * 0.6, 0, Math.PI * 2);
            ctx.fillStyle = this.color;
            ctx.globalAlpha = pt.alpha * this.alpha;
            ctx.fill();
        }

        ctx.globalAlpha = this.alpha;

        // 2. Draw action beam (Add = Green, Modify = Amber, Delete = Red)
        if (this.activeBeam) {
            const beamColors = { A: '#4ade80', M: '#facc15', D: '#f87171' };
            const beamColor = beamColors[this.activeBeam.type] || '#38bdf8';
            const pulse = 1 - this.activeBeam.progress;

            ctx.beginPath();
            ctx.moveTo(this.x, this.y);
            ctx.lineTo(this.activeBeam.node.x, this.activeBeam.node.y);
            ctx.strokeStyle = beamColor;
            ctx.lineWidth = 2 + pulse * 3;
            ctx.shadowColor = beamColor;
            ctx.shadowBlur = 12;
            ctx.stroke();
            ctx.shadowBlur = 0;

            // Impact ring on the target file node
            ctx.beginPath();
            ctx.arc(this.activeBeam.node.x, this.activeBeam.node.y, 6 + (1 - pulse) * 14, 0, Math.PI * 2);
            ctx.strokeStyle = beamColor;
            ctx.lineWidth = 1.5;
            ctx.stroke();
        }

        // 3. Draw avatar body (stylized developer badge)
        ctx.beginPath();
        ctx.arc(this.x, this.y, this.radius, 0, Math.PI * 2);
        ctx.fillStyle = '#0f172a';
        ctx.fill();
        ctx.lineWidth = 2.5;
        ctx.strokeStyle = this.color;
        ctx.stroke();

        // Inner silhouette head & shoulders
        ctx.fillStyle = this.color;
        ctx.beginPath();
        ctx.arc(this.x, this.y - 3, 3.5, 0, Math.PI * 2);
        ctx.fill();
        ctx.beginPath();
        ctx.arc(this.x, this.y + 6, 5.5, Math.PI, 0);
        ctx.fill();

        // 4. Draw contributor name tag
        ctx.font = '600 11px system-ui, -apple-system, sans-serif';
        ctx.textAlign = 'center';
        ctx.fillStyle = '#e2e8f0';
        ctx.fillText(this.name, this.x, this.y + this.radius + 14);

        ctx.restore();
    }
}

export class AvatarManager {
    constructor() {
        this.avatars = new Map();
    }

    /**
     * Spawns or retrieves a contributor avatar and triggers a file action.
     */
    dispatchCommitEvent({ author, action = 'M', fileNode }, canvasWidth, canvasHeight) {
        let avatar = this.avatars.get(author);

        if (!avatar) {
            // Spawn along outer perimeter
            const angle = Math.random() * Math.PI * 2;
            const spawnX = canvasWidth / 2 + Math.cos(angle) * (canvasWidth * 0.4);
            const spawnY = canvasHeight / 2 + Math.sin(angle) * (canvasHeight * 0.4);
            avatar = new ContributorAvatar(author, spawnX, spawnY);
            this.avatars.set(author, avatar);
        }

        avatar.assignAction(fileNode, action);
    }

    update(dt) {
        for (const [name, avatar] of this.avatars.entries()) {
            avatar.update(dt);
            if (avatar.alpha <= 0 && avatar.state === 'IDLE') {
                this.avatars.delete(name);
            }
        }
    }

    draw(ctx) {
        for (const avatar of this.avatars.values()) {
            avatar.draw(ctx);
        }
    }
}
